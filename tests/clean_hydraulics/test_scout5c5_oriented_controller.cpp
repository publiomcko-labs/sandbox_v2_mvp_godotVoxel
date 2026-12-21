#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_ORIENTED_CONTROLLER FAIL line="<<__LINE__<<" axis="<<axis<<" sign="<<sign<<" slope="<<slope<<" drag="<<drag<<std::endl;return 1;}}while(false)
int main(){
    for(std::size_t axis:{0u,2u})for(int sign:{-1,1})for(double slope:{-0.125,0.125})for(double drag:{0.0,0.5}){
        const auto other=2-axis;
        bool missing=false;
        auto get=[&](const std::array<std::int32_t,3>& k){
            FieldCell f;f.available=!(missing&&(sign==1?k[axis]>=1:k[axis]<=-2));f.revision=7;
            for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
                const double u=sign*(double(k[axis])+(axis==0?x:z));
                f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5+slope*u+0.5*std::max(0.0,u-1));
            }
            return f;
        };
        ScoutMotion m{};m.position[axis]=sign*0.45;m.position[other]=0.5;m.position[1]=5.75-slope*0.45;
        m.velocity[axis]=sign*1.5;m.velocity[1]=-1;m.velocity[other]=0.05;
        ScoutController c(m,10,0.5,10,100,7,1);
        auto run=[&](){for(int i=0;i<200000&&c.state()==ScoutControllerState::Running;++i)c.advance(get,7,1,1);return c.state();};
        CHECK(run()==ScoutControllerState::ContactUnresolved);
        const auto bracket=c.contact_interval();
        std::cout<<"C5_CONTACT position="<<sign*c.motion().position[axis]<<","<<c.motion().position[1]
                 <<" bracket="<<(bracket?(*bracket)[0]:-1)<<","<<(bracket?(*bracket)[1]:-1)<<std::endl;
        CHECK(c.commit_contact_approach(get,1,drag,0.25,7,1));
        const auto start=c.motion();const auto length=c.charged_length();const auto steps=c.steps();
        const double norm=std::sqrt(1+slope*slope);
        std::array<double,3> n{};n[axis]=sign*slope/norm;n[1]=1/norm;
        const auto probe=scout_slide(start,n,10,drag,0.45);
        std::cout<<"C5_FIXTURE start="<<sign*start.position[axis]<<" speed="<<sign*start.velocity[axis]
                 <<" end="<<sign*probe.position[axis]<<" end_speed="<<sign*probe.velocity[axis]<<std::endl;
        CHECK(sign*probe.position[axis]>=1&&sign*probe.velocity[axis]>0);
        missing=true;
        CHECK(!c.commit_edge_departure(get,0.45,7,1,axis,sign));
        CHECK(c.motion().position==start.position&&c.steps()==steps&&c.charged_length()==length);
        missing=false;
        CHECK(c.commit_edge_departure(get,0.45,7,1,axis,sign));
        CHECK(c.committed_slide()&&!c.committed_arc());
        const auto a=*c.committed_slide();
        const auto expected=scout_slide(start,a.normal,10,drag,a.duration);
        CHECK(c.motion().position[axis]==sign);
        for(std::size_t i=0;i<3;++i){
            CHECK(std::abs(c.motion().position[i]-expected.position[i])<1e-10);
            CHECK(std::abs(c.motion().velocity[i]-expected.velocity[i])<1e-12);
        }
        const auto edge=c.motion();
        CHECK(c.advance(get,7,1,1)==ScoutControllerState::Running);
        CHECK(c.committed_arc()&&c.committed_arc()->start.position==edge.position);
        CHECK(sign*c.motion().position[axis]>1);
        const auto flight=scout_ballistic(edge,10,c.committed_arc()->duration);
        CHECK(flight.position==c.motion().position&&flight.velocity==c.motion().velocity);
    }
    std::cout<<"C5_ORIENTED_CONTROLLER PASS signed XZ inclined drag contact edge ballistic"<<std::endl;
}
