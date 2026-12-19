#pragma once
#include <algorithm>
#include <vector>
#include <string>
#include <fstream>
#include <filesystem>
#include <cstdint>
#include <zlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <cstdlib>
namespace pio {
using Bytes=std::vector<unsigned char>;
struct ByteView {
 const unsigned char* ptr=nullptr;size_t len=0;
 const unsigned char* data()const{return ptr;} size_t size()const{return len;} bool empty()const{return len==0;}
 const unsigned char* begin()const{return ptr;} const unsigned char* end()const{return ptr+len;}
 unsigned char operator[](size_t i)const{return ptr[i];}
};
struct MappedFile {
 ByteView view{};
 explicit MappedFile(const std::string&p,size_t cap=64u*1024u*1024u){
  int fd=open(p.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW);if(fd<0)return;
  struct stat st{};if(fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0&&uint64_t(st.st_size)<=cap){
   void*mem=mmap(nullptr,size_t(st.st_size),PROT_READ,MAP_PRIVATE,fd,0);
   if(mem!=MAP_FAILED){view={static_cast<const unsigned char*>(mem),size_t(st.st_size)};madvise(mem,view.size(),MADV_RANDOM);}
  }close(fd);
 }
 ~MappedFile(){if(!view.empty())munmap(const_cast<unsigned char*>(view.data()),view.size());}
 MappedFile(const MappedFile&)=delete;MappedFile&operator=(const MappedFile&)=delete;
};
inline long memoryKiB(const char*path,const char*key){std::ifstream f(path);std::string line;while(std::getline(f,line)){if(line.compare(0,strlen(key),key)==0)return strtol(line.c_str()+strlen(key),nullptr,10);}return -1;}

inline bool safePath(const std::string&s){if(s.empty()||s.size()>512||s[0]=='/'||s.find('\\')!=std::string::npos||s.find(':')!=std::string::npos||s.find('\0')!=std::string::npos)return false;size_t p=0;while(p<s.size()){size_t q=s.find('/',p);auto a=s.substr(p,q==std::string::npos?s.size()-p:q-p);if(a.empty()||a=="."||a=="..")return false;if(q==std::string::npos)break;p=q+1;}return true;}
inline Bytes read(const std::string&p,size_t cap=64*1024*1024){std::ifstream f(p,std::ios::binary|std::ios::ate);if(!f)return {};auto n=f.tellg();if(n<=0||uint64_t(n)>cap)return {};Bytes b((size_t)n);f.seekg(0);if(!f.read((char*)b.data(),b.size()))return {};return b;}
inline std::string asString(const Bytes&b){return std::string(b.begin(),b.end());}
inline bool write(const std::string&p,const Bytes&b){std::error_code ec;std::filesystem::create_directories(std::filesystem::path(p).parent_path(),ec);std::ofstream f(p,std::ios::binary|std::ios::trunc);return (bool)f.write((const char*)b.data(),b.size());}
inline bool atomicBytes(const std::string&p,const Bytes&b){if(!write(p+".tmp",b))return false;if(rename((p+".tmp").c_str(),p.c_str())==0)return true;unlink((p+".tmp").c_str());return false;}
inline bool atomic(const std::string&p,const std::string&s){Bytes b(s.begin(),s.end());return atomicBytes(p,b);}
template<class B> inline uint32_t u32(const B&b,size_t o){if(o>b.size()||b.size()-o<4)throw std::runtime_error("ZIP/GLB truncado");return uint32_t(b[o])|uint32_t(b[o+1])<<8|uint32_t(b[o+2])<<16|uint32_t(b[o+3])<<24;}
template<class B> inline uint16_t u16(const B&b,size_t o){if(o>b.size()||b.size()-o<2)throw std::runtime_error("ZIP truncado");return b[o]|uint16_t(b[o+1])<<8;}
struct Entry{std::string name;uint32_t crc,packed,size,offset;uint16_t method,flags;};
struct Zip{
 Bytes owned;ByteView bytes;std::vector<Entry> entries;
 explicit Zip(Bytes b):owned(std::move(b)),bytes{owned.data(),owned.size()}{parse();}
 explicit Zip(ByteView b):bytes(b){parse();}
 Zip(const Zip&)=delete;Zip&operator=(const Zip&)=delete;
 void parse(){auto&x=bytes;if(x.size()<22)throw std::runtime_error("ZIP vazio");size_t end=x.size()-22,lo=end>65535?end-65535:0;while(u32(x,end)!=0x06054b50||end+22+u16(x,end+20)!=x.size()){if(end==lo)throw std::runtime_error("ZIP inválido");--end;}if(u16(x,end+4)||u16(x,end+6))throw std::runtime_error("ZIP multipartes");size_t n=u16(x,end+10),p=u32(x,end+16);if(n>8192||p>end)throw std::runtime_error("ZIP grande");uint64_t total=0;for(size_t i=0;i<n;i++){if(p+46>end||u32(x,p)!=0x02014b50)throw std::runtime_error("ZIP central inválido");size_t nl=u16(x,p+28),ex=u16(x,p+30),co=u16(x,p+32);if(p+46+nl+ex+co>end)throw std::runtime_error("ZIP truncado");std::string name((char*)x.data()+p+46,nl);Entry e{name,u32(x,p+16),u32(x,p+20),u32(x,p+24),u32(x,p+42),u16(x,p+10),u16(x,p+8)};p+=46+nl+ex+co;if(!safePath(name)||(e.flags&1)||e.size>64*1024*1024u||(total+=e.size)>192*1024*1024u)throw std::runtime_error("Arquivo ZIP não permitido");if(name.back()!='/')entries.push_back(e);}}
 Bytes get(const Entry&e){auto&x=bytes;size_t p=e.offset;if(u32(x,p)!=0x04034b50)throw std::runtime_error("ZIP local inválido");p+=30+u16(x,p+26)+u16(x,p+28);if(p>x.size()||e.packed>x.size()-p)throw std::runtime_error("ZIP truncado");Bytes b(e.size);if(e.method==0){if(e.size!=e.packed)throw std::runtime_error("ZIP tamanho inválido");std::copy_n(x.begin()+p,e.size,b.begin());}else if(e.method==8){z_stream z{};z.next_in=const_cast<unsigned char*>(x.data()+p);z.avail_in=e.packed;unsigned char dummy=0;z.next_out=b.empty()?&dummy:b.data();z.avail_out=b.empty()?1:b.size();if(inflateInit2(&z,-MAX_WBITS)!=Z_OK)throw std::runtime_error("Deflate");int r=inflate(&z,Z_FINISH);inflateEnd(&z);if(r!=Z_STREAM_END||z.total_out!=e.size)throw std::runtime_error("Deflate inválido");}else throw std::runtime_error("ZIP método não suportado");if(crc32(0,b.data(),b.size())!=e.crc)throw std::runtime_error("ZIP CRC inválido");return b;}
};
inline void put16(Bytes&b,uint32_t v){b.push_back(v&255);b.push_back((v>>8)&255);}inline void put32(Bytes&b,uint32_t v){put16(b,v);put16(b,v>>16);}
inline bool zipDirectory(const std::string&dir,const std::string&dest){Bytes b,c;size_t n=0;std::error_code ec;for(auto it=std::filesystem::recursive_directory_iterator(dir,ec);!ec&&it!=std::filesystem::recursive_directory_iterator();it.increment(ec)){if(!it->is_regular_file()||it->is_symlink())continue;std::string name=it->path().lexically_relative(dir).generic_string();if(!safePath(name)||++n>8192)return false;auto d=read(it->path().string());if(it->file_size()>d.size()||b.size()+d.size()>160*1024*1024)return false;uint32_t crc=crc32(0,d.data(),d.size()),off=b.size();put32(b,0x04034b50);put16(b,20);put16(b,0x800);put16(b,0);put16(b,0);put16(b,0);put32(b,crc);put32(b,d.size());put32(b,d.size());put16(b,name.size());put16(b,0);b.insert(b.end(),name.begin(),name.end());b.insert(b.end(),d.begin(),d.end());put32(c,0x02014b50);put16(c,20);put16(c,20);put16(c,0x800);put16(c,0);put16(c,0);put16(c,0);put32(c,crc);put32(c,d.size());put32(c,d.size());put16(c,name.size());put16(c,0);put16(c,0);put16(c,0);put16(c,0);put32(c,0);put32(c,off);c.insert(c.end(),name.begin(),name.end());}if(ec)return false;uint32_t off=b.size(),len=c.size();b.insert(b.end(),c.begin(),c.end());put32(b,0x06054b50);put16(b,0);put16(b,0);put16(b,n);put16(b,n);put32(b,len);put32(b,off);put16(b,0);return write(dest,b);}
}
