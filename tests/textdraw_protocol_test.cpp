#include "../textdraw_protocol.h"
#include "../vendor/RakNet/BitStream.h"
#include <cassert>
#include <iostream>
#include <random>
using namespace TextDrawProtocol;
int main() {
 std::vector<uint8_t> out;
 for (size_t n : {size_t(0),size_t(20),size_t(799),size_t(1024)}) {
  std::vector<uint8_t> p; WriteU16(p,2048);
  for(size_t i=0;i<63;++i) p.push_back(uint8_t(i+10));
  WriteU16(p,uint16_t(n)); for(size_t i=0;i<n;++i)p.push_back(uint8_t(i));
  assert(Show(p.data(),p.size()*8,out)); size_t kept=std::min(n,MaxTextBytes);
  assert(out.size()==69+kept);
  for(size_t i=0;i<45;++i)assert(out[i]==p[i]);
  assert(out[45]==0 && out[46]==0);
  for(size_t i=45;i<65;++i)assert(out[i+2]==p[i]);
  assert(ReadU16(out.data()+67)==kept);
  for(size_t i=0;i<kept;++i)assert(out[69+i]==p[67+i]);
  p[65]^=1;assert(!Show(p.data(),p.size()*8,out));
 }
 std::mt19937 rng(42);
 for(unsigned i=0;i<10000;++i){
  bool enable=i%2; uint32_t colour=rng(); RakNet::BitStream stream;
  stream.Write(enable); stream.Write(colour);
  assert(stream.GetNumberOfBitsUsed()==33);
  assert(Select(stream.GetData(),stream.GetNumberOfBitsUsed(),out));
  assert(out[0]==enable);
  for(int j=0;j<4;++j)assert(out[j+1]==uint8_t(colour>>(j*8)));
  uint8_t full[]={uint8_t(enable),uint8_t(colour),uint8_t(colour>>8),uint8_t(colour>>16),uint8_t(colour>>24)};
  assert(Select(full,40,out));for(int j=0;j<5;++j)assert(out[j]==full[j]);
 }
 std::vector<uint8_t> edit;WriteU16(edit,4095);WriteU16(edit,1000);edit.resize(1004,0xCF);
 assert(Edit(edit.data(),edit.size()*8,out));assert(out.size()==803 && ReadU16(out.data()+2)==799);
 uint8_t hide[]={0xFF,0x0F};assert(Hide(hide,16,out));assert(out.size()==2);
 hide[1]=0x10;assert(!Hide(hide,16,out));assert(!Hide(hide,17,out));
 for(uint32_t bits=0;bits<536;++bits){
  std::vector<uint8_t> small((bits+7)/8,0);assert(!Show(small.data(),bits,out));
 }
 assert(!Show(nullptr,0,out));assert(!Edit(nullptr,0,out));assert(!Select(nullptr,33,out));
 uint8_t x[5]={};assert(!Select(x,32,out));assert(!Select(x,39,out));
 std::cout<<"TextDraw protocol tests passed (including 10000 RakNet select packets)\n";
}
