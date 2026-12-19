#pragma once
#include "dependencies.hpp"
#include <span>
#include "telemetry.hpp"
namespace sandbox::clean_hydraulics {
// A capture is immutable for the duration of a producer call. Availability
// and revision must be checked by the terrain owner before supplying it.
struct Sdf16Capture {
    DependencyRoot origin{}, size{};
    std::uint64_t revision=0;
    bool available=false;
    std::span<const std::uint8_t> bytes;
    FieldCell read(const DependencyRoot& root,std::uint64_t current) const {
        FieldCell f{}; f.revision=current;
        if(!available||revision!=current)return f;
        std::array<std::int64_t,3> p{};
        std::int64_t count=1;
        for(int i=0;i<3;++i){
            if(size[i]<2||count>10000000/size[i])return f;
            count*=size[i];p[i]=std::int64_t(root[i])-origin[i];
            if(p[i]<0||p[i]>=std::int64_t(size[i])-1)return f;
        }
        if(bytes.size()!=static_cast<std::size_t>(count*2))return f;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
            const auto i=static_cast<std::size_t>(2*((p[2]+z)*size[0]*size[1]+(p[0]+x)*size[1]+p[1]+y));
            const int raw=int(bytes[i])+256*int(bytes[i+1]);
            const int v=raw>=32768?raw-65536:raw;
            f.corners[z*4+x*2+y]=std::max(float(v)/32767.0f,-1.0f)*500.0f;
        }
        f.available=true;return f;
    }
};
// Wrap every producer read. Failed or contradictory records fail closed.
class RecordingField {
    std::uint64_t revision_;
    std::size_t limit_;
    using ReadMap=std::map<DependencyRoot,FieldCell,std::less<DependencyRoot>,MeteredAllocator<std::pair<const DependencyRoot,FieldCell>>>;
    ReadMap reads_;
    bool failed_=false;
public:
    explicit RecordingField(std::uint64_t revision,std::size_t limit=32768,AllocationStats* stats=nullptr):revision_(revision),limit_(limit),reads_(std::less<DependencyRoot>{},MeteredAllocator<std::pair<const DependencyRoot,FieldCell>>(stats)){if(!limit||limit>262144)throw std::invalid_argument("read limit");}
    template<class Provider> FieldCell read(const DependencyRoot& root,Provider&& provider){
        if(failed_)return {};
        const auto f=provider(root);
        if(classify(f,Box{},revision_).state==Geometry::Unknown)return {};
        const auto it=reads_.find(root);
        if(it!=reads_.end()){if(it->second.corners!=f.corners){failed_=true;return {};}return f;}
        if(reads_.size()>=limit_){failed_=true;return {};}
        reads_.emplace(root,f);return f;
    }
    bool failed()const{return failed_;}
    const ReadMap* reads()const{return failed_?nullptr:&reads_;}
};
}
