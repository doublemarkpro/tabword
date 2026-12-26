// Decode every sample pack on the host and compare against the independent
// per-book PCM checksum recorded by the pack builder.
#include "../src/library.h"
#include "../src/codec.h"
#include <stdio.h>
#include <stdlib.h>

using namespace isle;
static int slot, card;
static PackIndex package;
static int16_t samples[AudioLimit+1];
#define CHECK(x) do { if(!(x)) { \
  fprintf(stderr,"sample audio: slot=%d card=%d line=%d: %s\n",slot,card,__LINE__,#x); \
  exit(1); \
} } while(0)

static uint32_t crcByte(uint32_t crc,uint8_t byte){
  crc^=byte;
  for(int i=0;i<8;++i)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
  return crc;
}

int main(int argc,char **argv){
  CHECK(argc==1+2*TotalBooks);
  int clips=0;
  for(slot=0;slot<TotalBooks;++slot){
    card=-1;
    CHECK(!strcmp(argv[2*slot+1],BookIds[slot]));
    char *end=nullptr;
    const char *hex=argv[2*slot+2];
    uint32_t expected=strtoul(hex,&end,16);
    CHECK(strlen(hex)==8 && !*end);
    char path[64];
    snprintf(path,sizeof path,"books/%s.wib",BookIds[slot]);
    FILE *f=fopen(path,"rb");
    CHECK(f && !fseek(f,0,SEEK_END));
    const long size=ftell(f);
    CHECK(size>=long(sizeof(PackHeader)) && size<=long(PackLimit) && !fseek(f,0,SEEK_SET));
    auto *raw=static_cast<uint8_t*>(malloc(size));
    CHECK(raw && fread(raw,1,size,f)==size_t(size) && !fclose(f));
    auto &h=*reinterpret_cast<const PackHeader*>(raw);
    uint32_t crc=~0u;
    for(long i=16;i<size;++i)crc=crcByte(crc,raw[i]);
    CHECK(h.crc==~crc && package.parse(raw,size,slot));
    const auto &book=package.view;
    CHECK(book.count==12 && book.lessons==2);
    uint32_t pcm=~0u;
    for(card=0;card<book.count;++card){
      const auto &row=book.rows[card];
      const Part fragments[]={row.voice,row.sentence};
      for(auto part:fragments){
        CHECK(part.offset<book.bytes && part.size<=book.bytes-part.offset);
        CHECK(part.size>1000 && part.size<=AudioLimit/2);
        samples[2*part.size]=12345;
        decodeVoice(raw+part.offset,part.size,samples);
        CHECK(samples[2*part.size]==12345);
        int peak=0;
        int64_t energy=0;
        for(unsigned k=0;k<2*part.size;++k){
          int v=samples[k];
          if(abs(v)>peak)peak=abs(v);
          energy+=int64_t(v)*v;
          pcm=crcByte(crcByte(pcm,uint8_t(v)),uint8_t(uint16_t(v)>>8));
        }
        CHECK(peak>2000 && energy>int64_t(250*250)*2*part.size);
        ++clips;
      }
    }
    CHECK(~pcm==expected);
    free(raw);
  }
  printf("PASS sample audio: %d packs, %d clips, PCM checksums, signal levels and bounds\n",
         TotalBooks,clips);
}
