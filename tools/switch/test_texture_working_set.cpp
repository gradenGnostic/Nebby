#include "nebby_command_cache.h"
#include <cassert>
#include <memory>
#include <cstdio>
using Map=std::unordered_map<unsigned,std::shared_ptr<std::vector<unsigned char>>>;
static auto insert(Map& m,unsigned id,size_t n){
 auto stats=Nebby::SwitchPica::TrimSnapshotCache(m,id,n,64U<<20,1024,
     [](const auto& p){return p->size();});
 m[id]=std::make_shared<std::vector<unsigned char>>(n,static_cast<unsigned char>(id));
 return stats;
}
int main(){
 Map m;
 for(unsigned i=0;i<600;++i){auto s=insert(m,i,16384);assert(s.evictions==0&&s.bytes<=64U<<20);}
 for(unsigned pass=0;pass<20;++pass)for(unsigned i=0;i<600;++i)assert(m.contains(i));
 auto retained=m.at(17);auto s=insert(m,17,32768);assert(s.evictions==0&&m.size()==600);
 assert(retained->size()==16384&&m.at(17)->size()==32768); // pending draws keep immutable ownership
 for(unsigned i=600;i<1600;++i){s=insert(m,i,16384);assert(s.entries<=1024&&s.bytes<=64U<<20);}
 assert(m.size()==1024);
 s=insert(m,9000,64U<<20);assert(s.entries==1&&s.bytes==(64U<<20));
 bool threw=false;try{insert(m,9001,(64U<<20)+1);}catch(const std::runtime_error&){threw=true;}assert(threw);
 puts("texture working set: 600 textures retained; 1024-entry/64MiB caps and immutable ownership preserved");
}
