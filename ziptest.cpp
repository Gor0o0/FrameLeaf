#include "zip.hpp"
#include <fstream>
#include <cassert>
int main(int argc,char** argv){
    if(argc!=2)return 2;
    std::ofstream out(argv[1],std::ios::binary);
    StoreZip zip([&](const void* p,size_t n){out.write(static_cast<const char*>(p),n);if(!out)throw std::runtime_error("write");});
    const unsigned char b[]{0x89,0x50,0x4e,0x47,0x00,0xff};
    const unsigned char crc[]="123456789";
    assert(StoreZip::crc32(crc,9)==0xcbf43926u);
    zip.add(u8"Первая минута/001.png",b,sizeof b);
    zip.add(u8"Мои кадры/016.png",crc,9);
    zip.finish();
    out.close();return !out;
}
