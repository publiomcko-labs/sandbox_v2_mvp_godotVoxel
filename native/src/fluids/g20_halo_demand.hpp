#pragma once
// Bounded streaming hints, not a terrain authority or mass grid.
#include "rpl0_core.hpp"
#include <map>
#include <tuple>
#include <algorithm>
namespace sandbox::rpl {
struct HaloDemand {
    Vec3 point{},center{};
    bool missing=false,predicted=false;
    double reach=0;
};
class HaloDemandCollector {
public:
    static constexpr int cell_m=32;
    static constexpr std::size_t max_cells=64;
    using Key=std::tuple<int,int,int>;
    explicit HaloDemandCollector(Vec3 camera):camera_(camera){}
    static bool safe(Vec3 p){
        return p.finite()&&std::max({std::abs(p.x),std::abs(p.y),std::abs(p.z)})<1000000.;
    }
    static Key key(Vec3 p){
        return {static_cast<int>(std::floor(p.x/cell_m)),
                static_cast<int>(std::floor(p.y/cell_m)),
                static_cast<int>(std::floor(p.z/cell_m))};
    }
    static Vec3 center(Key k){
        const auto [x,y,z]=k;
        return {(x+.5)*cell_m,(y+.5)*cell_m,(z+.5)*cell_m};
    }
    bool outside_inner(Vec3 p)const {
        const auto d=p-camera_;
        return std::max({std::abs(d.x),std::abs(d.y),std::abs(d.z)})>32.;
    }
    void observe(Vec3 p,bool missing,bool predicted=false,double reach=0){
        if(missing)++missing_samples;
        if(!safe(p)||(!missing&&!outside_inner(p)))return;
        const auto k=key(p);
        if(last_ && *last_==k && !missing && !predicted)return;
        last_=k;
        auto it=demands.find(k);
        if(it==demands.end()){
            if(demands.size()>=max_cells){
                if(!missing){++deferred;return;}
                auto victim=std::find_if(demands.begin(),demands.end(),
                    [](const auto& e){return !e.second.missing;});
                if(victim==demands.end()){++deferred;return;}
                demands.erase(victim);++deferred;
            }
            it=demands.emplace(k,HaloDemand{p,center(k),missing,predicted,reach}).first;
        }
        if(missing&&!it->second.missing)it->second.point=p;
        it->second.missing|=missing;
        it->second.predicted|=predicted;
        it->second.reach=std::max(it->second.reach,reach);
    }
    void predict(const Parcel& p){
        const double speed=p.velocity_mps.norm();
        if(!std::isfinite(speed)||!safe(p.position_m))return;
        const double horizon=std::min(.75,8./std::max(1.,speed));
        const auto end=p.position_m+p.velocity_mps*horizon+Vec3{0,-.5*gravity_mps2*horizon*horizon,0};
        const double extent=std::max({p.half_axes_m.x,p.half_axes_m.y,p.half_axes_m.z});
        if(!std::isfinite(extent))return;
        observe(end,false,true,std::clamp(speed*horizon+extent,0.,16.));
    }
    std::map<Key,HaloDemand> demands;
    std::size_t missing_samples=0,deferred=0;
private:
    Vec3 camera_;
    std::optional<Key> last_;
};
}
