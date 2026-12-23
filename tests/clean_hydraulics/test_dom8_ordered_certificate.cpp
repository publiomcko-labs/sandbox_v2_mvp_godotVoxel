#include "clean_hydraulics/scout_ordered_certificate.hpp"
#include <iostream>
#include <set>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"DOM8C ORDERED CERTIFICATE FAIL line="<<__LINE__<<"\n";return 1;}}while(false)
int main(){
    const auto plane=[](const DependencyRoot& root){FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)f.corners[z*4+x*2+y]=float(root[1]+y);
        return f;
    };
    const CapsulePoint a{0.3,0.0265,0.3},b{0.4,0.0265,0.3},up{0,1,0};
    auto r=scout_capsule_certificate(plane,a,b,true,false,up,7,256);
    CHECK(r.contact==CapsuleContact::Supported&&r.eligible&&r.capsule!=CapsuleState::Free);
    r=scout_capsule_certificate(plane,a,{0.4,0.0267,0.3},true,true,up,7,256);
    CHECK(r.eligible&&r.contact==CapsuleContact::RecoverySupported);
    r=scout_capsule_certificate(plane,{0.3,0.020,0.3},{0.3,0.025,0.3},true,true,up,7,256);
    CHECK(r.contact==CapsuleContact::PenetrationRecovery&&!r.eligible);
    r=scout_capsule_certificate(plane,a,b,true,false,{1,0,0},7,256);
    CHECK(!r.eligible);
    r=scout_capsule_certificate(plane,{0.3,0.0265,0.3},{0.4,0.0261,0.3},true,true,up,7,256);
    CHECK(!r.eligible);
    r=scout_capsule_certificate(plane,{0.3,0.1,0.3},{0.4,0.1,0.3},false,false,up,7,256);
    CHECK(r.capsule==CapsuleState::Free&&r.eligible);
    auto curved=[](const DependencyRoot& root){FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)f.corners[z*4+x*2+y]=float(root[1]+y)+0.1f*float((root[0]+x)*(root[2]+z));
        return f;
    };
    r=scout_capsule_certificate(curved,{0.3,0.2,0.3},{0.4,0.2,0.3},false,false,up,7,256);
    CHECK(r.eligible&&r.capsule==CapsuleState::Free);
    r=scout_capsule_certificate(curved,{0.3,-0.2,0.3},{0.4,-0.2,0.3},false,false,up,7,256);
    CHECK(!r.eligible&&r.capsule==CapsuleState::Blocked);
    r=scout_capsule_certificate(curved,{0.3,0.2,0.3},{0.4,0.2,0.3},false,false,up,7,1);
    CHECK(!r.eligible&&r.capsule==CapsuleState::Limit);
    // A genuinely curved trilinear surface, not a fitted affine plane.
    auto gentle=[](const DependencyRoot& root){FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=float(root[1]+y)+0.0001f*float((root[0]+x)*(root[2]+z));
        return f;
    };
    r=scout_capsule_certificate(gentle,a,b,true,false,up,7,256);
    CHECK(r.eligible&&r.contact==CapsuleContact::Supported&&r.physical==CapsuleState::Free&&r.capsule!=CapsuleState::Free);
    r=scout_capsule_certificate(gentle,a,{0.4,0.0267,0.3},true,true,up,7,256);
    CHECK(r.eligible&&r.contact==CapsuleContact::RecoverySupported&&r.physical==CapsuleState::Free);
    r=scout_capsule_certificate(gentle,{0.3,0.020,0.3},{0.3,0.025,0.3},true,true,up,7,256);
    CHECK(!r.eligible&&r.contact==CapsuleContact::PenetrationRecovery&&r.physical==CapsuleState::Blocked);
    r=scout_capsule_certificate(gentle,a,b,true,false,{1,0,0},7,256);
    CHECK(!r.eligible&&!r.support_normal);
    r=scout_capsule_certificate(gentle,b,{0.3,0.0261,0.3},true,true,up,7,256);
    CHECK(!r.eligible);
    r=scout_capsule_certificate(gentle,a,b,true,false,up,7,2);
    CHECK(!r.eligible&&r.capsule==CapsuleState::Limit);
    auto broken_face=[&](const DependencyRoot& root){auto f=gentle(root);if(root[1]==-1)f.corners[1]+=0.1f;return f;};
    r=scout_capsule_certificate(broken_face,a,b,true,false,up,7,256);
    CHECK(!r.eligible&&r.capsule==CapsuleState::Unknown);
    // Owner replay d45c98ac, exact SDF16 root (-1,19,18), step 64/65.
    // The first native cast itself is not proved physically clear; the
    // subsequent applied projection produces a guarded negative witness.
    const DependencyRoot owner_root{-1,19,18};
    const std::array<std::uint8_t,16> owner_bytes{207,255,16,0,224,255,32,0,207,255,16,0,224,255,32,0};
    const auto real_field=[&](const DependencyRoot& root){
        if(root!=owner_root)return FieldCell{};
        return Sdf16Capture{root,{2,2,2},0,true,owner_bytes}.read(root,0);
    };
    const CapsulePoint p63{-0.46875,19.657848358154297,18.53125};
    const CapsulePoint p64{-0.46875,19.64490509033203,18.53125};
    const CapsulePoint p65{-0.45841115713119507,19.6416015625,18.53125};
    CHECK(scout_physical_sweep(real_field,p63,p64,0,256).physical!=CapsuleState::Free);
    CHECK(scout_physical_sweep(real_field,p64,p65,0,256).physical==CapsuleState::Blocked);
    const CapsulePoint safe_prefix{p63[0],(p63[1]+p64[1])*0.5,p63[2]};
    CHECK(scout_physical_sweep(real_field,p63,safe_prefix,0,256).physical==CapsuleState::Free);
    CHECK(scout_physical_sweep(real_field,safe_prefix,p64,0,256).physical!=CapsuleState::Free);
    CHECK(scout_physical_sweep(real_field,p63,safe_prefix,0,1).physical==CapsuleState::Limit);
    // Raw -32768/-32767 both decode to -500; byte identity must still reject.
    std::array<std::uint8_t,16> raw{};for(std::size_t i=0;i<16;i+=2){raw[i]=0x40;raw[i+1]=0x01;}
    std::uint64_t generation=9;std::set<DependencyRoot> owned;
    auto capture=[&](const DependencyRoot& root){return ScoutGeoCapture{root,7,true,raw,generation};};
    auto current=[&](){return generation;};
    auto retain=[&](std::uint64_t owner,const DependencyRoot& root,std::uint64_t gen){return owner==1&&gen==9&&owned.insert(root).second;};
    auto release=[&](std::uint64_t owner,const DependencyRoot& root){return owner==1&&owned.erase(root)==1;};
    const CapsulePoint c{0.3,0.4,0.3},d{0.4,0.4,0.3};
    {
        ScoutOrderedCertificate route(1,7,9);
        CHECK(route.piece(capture,current,retain,1,1,c,d,false,false,up,256).eligible);
        CHECK(route.piece(capture,current,retain,1,2,c,d,false,false,up,256).eligible);
        CHECK(route.roots()>0&&route.seal(1,2,7,9));
        CHECK(route.revalidate(capture,current,retain,7,1)==DependencyState::Ready&&route.full(7,9));
        CHECK(!route.full(7,10));route.retire();CHECK(!route.full(7,9));
        CHECK(route.drain(release,1)==1&&route.drained()&&owned.empty());
    }
    {
        ScoutOrderedCertificate route(1,7,9);
        CHECK(route.piece(capture,current,retain,1,1,c,d,false,false,up,256).eligible);
        CHECK(route.piece(capture,current,retain,1,2,c,d,false,false,up,256).eligible);
        CHECK(route.seal(1,2,7,9));raw[0]^=1;
        CHECK(route.revalidate(capture,current,retain,7,1)==DependencyState::Changed&&!route.full(7,9));
        route.retire();route.drain(release,32768);CHECK(owned.empty()&&route.drained());
    }
    {
        ScoutOrderedCertificate route(1,7,9);
        CHECK(route.piece(capture,current,retain,1,1,c,d,false,false,up,256).eligible);
        CHECK(route.piece(capture,current,retain,1,2,c,d,false,false,up,256).eligible);
        CHECK(route.seal(1,2,7,9));generation=10;
        CHECK(route.revalidate(capture,current,retain,7,1)==DependencyState::Stale&&!route.full(7,9));
        route.retire();route.drain(release,32768);CHECK(owned.empty());
    }
    generation=9;
    {
        ScoutOrderedCertificate route(1,7,9);
        CHECK(route.piece(capture,current,retain,1,1,c,d,false,false,up,256).eligible);
        CHECK(!route.piece(capture,current,retain,2,2,c,d,false,false,up,256).eligible);
        CHECK(!route.seal(1,2,7,9)&&!route.full(7,9));
        route.retire();
        CHECK(route.drain([](auto,const auto&){return false;},1)==0&&!route.drained());
        CHECK(route.drain(release,1)==1&&route.drained()&&owned.empty());
    }
    {
        for(std::size_t i=0;i<16;i+=2){raw[i]=0;raw[i+1]=128;}
        ScoutOrderedCertificate route(1,7,9);
        CHECK(!route.piece(capture,current,retain,1,1,c,d,false,false,up,256).eligible);
        CHECK(!route.piece(capture,current,retain,1,2,c,d,false,false,up,256).eligible);
        CHECK(route.seal(1,2,7,9));
        raw[0]=1; // identical decoded float for this corner
        CHECK(route.revalidate(capture,current,retain,7,1)==DependencyState::Changed&&!route.full(7,9));
        route.retire();route.drain(release,32768);CHECK(owned.empty());
    }
    std::cout<<"DOM8C ORDERED CERTIFICATE CORE PASS\n";
}
