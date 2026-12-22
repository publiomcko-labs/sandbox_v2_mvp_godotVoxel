#include "content_registry/spill_catalogue.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace sandbox::content;
struct Temp {
    fs::path path=fs::temp_directory_path()/("dom8c_catalogue_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Temp(){fs::create_directories(path/"fixture"/"content");}
    ~Temp(){std::error_code ec;fs::remove_all(path,ec);}
};
template<class F> void rejected(F f){
    bool failed=false;try{f();}catch(const std::exception&){failed=true;}assert(failed);
}
void save(const fs::path& path,const Json& data){
    std::ofstream f(path,std::ios::binary);f<<data.dump();assert(f.good());
}
int main(){
    Temp tmp;const auto mod=tmp.path/"fixture",content=mod/"content";
    save(mod/"manifest.json",{{"mod_id","fixture"},{"version","1.0.0"},{"schema_version",1},{"script_policy","data_only"},{"dependencies",Json::array()},{"content_roots",Json::array({"content"})}});
    save(content/"water.json",{{"id","fixture:water"},{"type","liquid"},{"data",{{"density",1000},{"viscosity",1}}}});
    const Json data={{"world","producers"},{"seed",20261119},{"material","fixture:water"},{"root",Json::array({0,20,18})},{"offset",Json::array({0,8,8})},{"level",1}};
    auto record=[&](const std::string& name,const Json& d){save(content/(name+".json"),{{"id","fixture:"+name},{"type","spill_observation_sink"},{"data",d}});};
    record("first",data);
    auto foreign=data;foreign["world"]="other";record("foreign",foreign);
    auto wrong_seed=data;wrong_seed["seed"]=20261120;record("second_seed",wrong_seed);
    const auto registry=initial_registry();
    const auto pinned=load({tmp.path},registry);
    const auto sinks=spill_catalogue(*pinned,"producers",20261119,7,11);
    assert(sinks&&sinks->size()==1&&sinks->front().id==pinned->indices.at("fixture:first")+1);
    assert(sinks->front().revision==7&&sinks->front().generation==11&&sinks->front().material==fluid_id(*pinned,"fixture:water"));
    assert(sinks->front().cell.level==1);
    assert(spill_catalogue(*pinned,"missing",20261119,7,11)->empty());
    auto changed=data;changed["root"]=Json::array({1,20,18});record("first",changed);
    rejected([&]{(void)load({tmp.path},registry,&pinned->pins);});
    assert(spill_catalogue(*pinned,"producers",20261119,7,11)->front().cell.root[0]==0);
    changed=data;changed["offset"]=Json::array({1,8,8});record("first",changed);
    rejected([&]{(void)load({tmp.path},registry);});
    changed=data;changed["root"]=Json::array({UINT64_MAX,20,18});record("first",changed);
    rejected([&]{(void)load({tmp.path},registry);});
    changed=data;changed["material"]="fixture:missing";record("first",changed);
    rejected([&]{(void)load({tmp.path},registry);});
    changed=data;changed["authorized"]=true;record("first",changed);
    rejected([&]{(void)load({tmp.path},registry);});
    std::cout<<"DOM8C PINNED CATALOGUE PASS\n";
}
