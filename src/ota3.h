#include "ota_key.h"
constexpr uint32_t ReleaseID=30203;
bool verifySignature(const uint8_t *hash,const uint8_t *sig,size_t n){
  mbedtls_pk_context pk;mbedtls_pk_init(&pk);
  bool ok=mbedtls_pk_parse_public_key(&pk,OtaKey,sizeof OtaKey)==0 &&
    mbedtls_pk_verify(&pk,MBEDTLS_MD_SHA256,hash,32,sig,n)==0;
  mbedtls_pk_free(&pk);return ok;
}
bool installOTA(const uint8_t *bytes,size_t len){
  if(trial||!bytes||len<4096||bytes[0]!=0xe9||bytes[12]!=18||bytes[13]!=0)return false;
  size_t sig=len-1-bytes[len-1],size=sig-4;
  uint32_t version;memcpy(&version,bytes+size,4);
  const auto dst=esp_ota_get_next_update_partition(nullptr);
  if(!dst||size>dst->size||version<=ReleaseID)return false;
  uint8_t hash[32];
  if(mbedtls_sha256(bytes,sig,hash,0)!=0 || !verifySignature(hash,bytes+sig,bytes[len-1]))return false;
  esp_ota_handle_t handle=0;
  if(!familyFlushTime()||!history3.flush(true)||esp_ota_begin(dst,size,&handle)!=ESP_OK)return false;
  if(esp_ota_write(handle,bytes,size)!=ESP_OK){esp_ota_abort(handle);return false;}
  return esp_ota_end(handle)==ESP_OK && esp_ota_set_boot_partition(dst)==ESP_OK;
}
