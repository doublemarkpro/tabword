#pragma once
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_ops.h>
#include <driver/ppa.h>
#include <atomic>

// M5GFX 0.3.1 creates exactly one DPI frame. Retain its panel setup and
// request two native buffers from the same IDF driver on the original Tab5.
namespace tab5lcd {
static esp_lcd_panel_handle_t panel=nullptr;
}
extern "C" esp_err_t __real_esp_lcd_new_panel_dpi(esp_lcd_dsi_bus_handle_t,
    const esp_lcd_dpi_panel_config_t*,esp_lcd_panel_handle_t*);
extern "C" esp_err_t __wrap_esp_lcd_new_panel_dpi(esp_lcd_dsi_bus_handle_t bus,
    const esp_lcd_dpi_panel_config_t* cfg,esp_lcd_panel_handle_t* out){
  if(cfg && out && cfg->num_fbs==1 && cfg->video_timing.h_size==720 &&
      cfg->video_timing.v_size==1280 && cfg->pixel_format==LCD_COLOR_PIXEL_FORMAT_RGB565){
    auto two=*cfg;
    two.num_fbs=2;
    if(__real_esp_lcd_new_panel_dpi(bus,&two,out)==ESP_OK){
      tab5lcd::panel=*out;
      return ESP_OK;
    }
  }
  return __real_esp_lcd_new_panel_dpi(bus,cfg,out);
}

namespace tab5lcd {
class Presenter {
  static constexpr unsigned W=1280,H=720,Bytes=W*H*2;
  uint16_t* fb[2]={};
  ppa_client_handle_t client=nullptr;
  std::atomic<uint32_t> eof{0};
  volatile int isrCore=-1;
  unsigned front=0;
  bool cw=true;
  bool enabled=false,waiting=false;
  uint32_t submitted=0;
  static bool IRAM_ATTR onComplete(esp_lcd_panel_handle_t,esp_lcd_dpi_panel_event_data_t*,void* p){
    auto* self=static_cast<Presenter*>(p);
    self->isrCore=xPortGetCoreID();
    self->eof.fetch_add(1,std::memory_order_release);
    return false;
  }
  // On ESP32-P4 ES the DMA EOF interrupt chooses the next scan-out buffer
  // before reporting completion. On different cores allow an in-flight ISR.
  bool fence(void (*service)()){
    uint32_t start=millis();
    unsigned need=isrCore==xPortGetCoreID()?1:2;
    while(uint32_t(eof.load(std::memory_order_acquire)-submitted)<need){
      if(millis()-start>90){++timeouts;return false;}
      if(service)service();
      delay(1);
    }
    waiting=false;
    return true;
  }
  inline unsigned index(unsigned x,unsigned y) const {
    return cw?x*H+(H-1-y):(W-1-x)*H+y;
  }
  // A CPU fallback still writes exclusively to the hidden page. Tiles are
  // internal cache work units, never individually submitted to the LCD.
  void rotateCPU(uint16_t* dst,const uint16_t* src,bool swap,void(*service)()){
    uint16_t tmp[16][32];
    for(unsigned y=0;y<H;y+=16){
      for(unsigned x=0;x<W;x+=32){
        for(int i=0;i<16;++i)memcpy(tmp[i],src+W*(y+i)+x,64);
        for(int j=0;j<32;++j)for(int i=0;i<16;++i){
          uint16_t c=tmp[i][j];
          dst[index(x+j,y+i)]=swap?__builtin_bswap16(c):c;
        }
      }
      if(service)service();
    }
  }
  bool rotatePPA(uint16_t* dst,const uint16_t* src,bool swap){
    if(!client)return false;
    ppa_srm_oper_config_t op{};
    op.in.buffer=src;
    op.in.pic_w=op.in.block_w=W;
    op.in.pic_h=op.in.block_h=H;
    op.in.srm_cm=PPA_SRM_COLOR_MODE_RGB565;
    op.out.buffer=dst;
    op.out.buffer_size=Bytes;
    op.out.pic_w=H;op.out.pic_h=W;
    op.out.srm_cm=PPA_SRM_COLOR_MODE_RGB565;
    op.rotation_angle=cw?PPA_SRM_ROTATION_ANGLE_270:PPA_SRM_ROTATION_ANGLE_90;
    op.scale_x=op.scale_y=1.0f;
    op.byte_swap=swap;
    op.mode=PPA_TRANS_MODE_BLOCKING;
    return ppa_do_scale_rotate_mirror(client,&op)==ESP_OK;
  }
 public:
  uint32_t flips=0,accelerated=0,timeouts=0,errors=0,worstUs=0,copyUs=0;
  uint64_t totalUs=0;
  void begin(){
    void* a=nullptr;void* b=nullptr;
    if(!panel || esp_lcd_dpi_panel_get_frame_buffer(panel,2,&a,&b)!=ESP_OK
        || !a || !b || a==b)return;
    fb[0]=static_cast<uint16_t*>(a);
    fb[1]=static_cast<uint16_t*>(b);
    // Detect M5GFX's internal rotation, including a possible panel offset.
    // At setup the screen is black and these two corners are still clear.
    M5.Display.drawPixel(0,0,TFT_WHITE);
    bool first=fb[0][H-1]==0xffff, second=fb[0][(W-1)*H]==0xffff;
    M5.Display.drawPixel(0,0,TFT_BLACK);
    if(first==second)return;
    cw=first;
    esp_lcd_dpi_panel_event_callbacks_t cb{};
    cb.on_frame_buf_complete=onComplete;
    if(esp_lcd_dpi_panel_register_event_callbacks(panel,&cb,this)!=ESP_OK)return;
    submitted=eof.load();
    if(!fence(nullptr))return;
    if(!((uintptr_t(fb[0])|uintptr_t(fb[1]))&127)){
      ppa_client_config_t cfg{};
      cfg.oper_type=PPA_OPERATION_SRM;
      cfg.max_pending_trans_num=1;
      cfg.data_burst_length=PPA_DATA_BURST_LENGTH_64;
      if(ppa_register_client(&cfg,&client)!=ESP_OK)client=nullptr;
    }
    enabled=true;
  }
  bool active() const {return enabled;}
  uint32_t frames() const {return eof.load();}
  uint16_t pixel(int x,int y) const {
    return enabled?fb[front][index(x,y)]:M5.Display.readPixel(x,y);
  }
  void present(const uint16_t* src,bool swap,void (*service)()){
    if(waiting && !fence(service))return; // Never write into an uncertain front page.
    uint32_t start=micros();
    uint16_t* dst=fb[front^1];
    if(rotatePPA(dst,src,swap))++accelerated;
    else rotateCPU(dst,src,swap,service);
    if(service)service();
    copyUs=micros()-start;
    if(esp_lcd_panel_draw_bitmap(panel,0,0,H,W,dst)!=ESP_OK){++errors;return;}
    submitted=eof.load(std::memory_order_acquire);
    waiting=true;
    front^=1;
    if(!fence(service))return;
    ++flips;
    const uint32_t us=micros()-start;
    totalUs+=us;
    if(us>worstUs)worstUs=us;
  }
};
}
