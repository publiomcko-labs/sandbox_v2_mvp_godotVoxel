#include "fluids/transport_core.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>
using namespace sandbox::fluids;
struct Geometry : GeometryProvider {
    std::vector<SegmentGeometry> channel{{1.0,0.25,0},{1.0,0.25,0},{1.0,0.25,1}};
    std::vector<SegmentGeometry> describe(const Id&) const override {return channel;}
};
CapacityCurve curve(Litres max=300000,double top=20) {
    return CapacityCurve({{0,0},{top/2,max/2},{top,max}});
}
Portal gate(Id id,Id from,Id to,Id material="hydro:water",double sill=2) {
    Portal p;p.id=id;p.source=from;p.destination=to;p.material_id=material;
    p.sill_m=sill;p.area_m2=0.12;p.max_lps=5000;return p;
}
void all(const Core& c) {c.audit();}
template<class F> bool rejects(F&& fn) {
    try {fn();}catch(const std::exception&){return true;}
    return false;
}
void test_curves() {
    auto c=curve();
    assert(c.head(0)==0 && c.head(300000)==20);
    assert(c.head(225000)==15);
    assert(c.volume_at(15)==225000);
    assert(c.volume_at(-10)==0 && c.volume_at(999)==300000);
    assert(rejects([]{CapacityCurve bad({{0,0},{1,0}});(void)bad;}));
    assert(rejects([]{CapacityCurve bad({{0,0},{1,2},{0.5,3}});(void)bad;}));
    assert(rejects([&]{(void)c.head(-1);}));
    assert(rejects([&]{(void)c.head(300001);}));
    assert(checked_sum(4,5)==9);
    assert(rejects([]{(void)checked_sum(std::numeric_limits<Litres>::max(),1);}));
}
Core make_core(std::size_t budget=8) {
    Core c(budget);
    c.register_material({"hydro:water",1000,1});
    c.register_material({"hydro:lava",3100,400});
    return c;
}
void test_causal_channel_and_pause() {
    auto c=make_core();Geometry geom;
    c.add_finite("dam","hydro:water",curve(),300000);
    c.add_finite("receiver","hydro:water",curve(800000,12),0);
    c.add_link("channel",gate("channel","dam","receiver"),geom);
    const auto initial=c.ledger("hydro:water").initial;
    const auto delay=c.link("channel").segments[0].travel_ticks;
    assert(delay>=2);
    assert(c.link("channel").segments.front().velocity_mps>0);
    assert(c.link("channel").visible_span(c.link("channel").segments.front()).second==0.0);
    bool saw_front=false,arrived=false,draining=false,upper_dried=false;
    Litres previous_dam=c.reservoir("dam").litres;
    for(int i=0;i<100;++i) {
        auto report=c.tick();all(c);
        assert(report.individual_reservoir_ticks==0);
        assert(c.link("channel").last_admitted_litres>=0);
        assert(c.link("channel").last_delivered_litres>=0);
        assert(c.link("channel").effective_area_m2>=0);
        assert(report.processed_link_ticks<=8);
        assert(c.reservoir("dam").litres<=previous_dam);
        previous_dam=c.reservoir("dam").litres;
        assert(c.ledger("hydro:water").initial==initial);
        if(i==0){
            assert(c.link("channel").volume_litres>0);
            assert(c.reservoir("receiver").litres==0);
            assert(c.link("channel").phase==LinkPhase::Advance);
            const auto span=c.link("channel").visible_span(c.link("channel").segments.front());
            assert(span.first==0.0 && span.second>0.0 && span.second<0.2);
        }
        if(i+1<static_cast<int>(delay)) {
            assert(c.link("channel").wet_end()==0);
            assert(c.reservoir("receiver").litres==0);
        }
        saw_front|=c.link("channel").wet_end()>0 && c.link("channel").wet_end()<3;
        if(c.reservoir("receiver").litres>0)arrived=true;
        if(i==30){
            assert(c.link("channel").volume_litres>0);
            c.set_portal_open("channel",false);
            const auto admitted=c.link("channel").lifetime_admitted;
            c.tick();all(c);
            assert(c.link("channel").lifetime_admitted==admitted);
            assert(c.link("channel").phase==LinkPhase::Drain);
            draining=true;
        }
        if(i>32 && c.link("channel").wet_start()>0 && c.link("channel").volume_litres>0)
            upper_dried=true;
    }
    assert(saw_front && arrived && draining && upper_dried);
    for(int i=0;i<100;++i){c.tick();all(c);}
    assert(c.link("channel").volume_litres==0);
    assert(c.link("channel").phase==LinkPhase::Dormant);
    assert(c.reservoir("dam").activity==Activity::Stable);
    assert(c.active_link_count()==0);
    for(int i=0;i<25;++i) {
        auto report=c.tick();
        assert(report.processed_link_ticks==0 && report.individual_reservoir_ticks==0);
    }
    auto admitted=c.link("channel").lifetime_admitted;
    c.set_portal_open("channel",true);
    c.tick();all(c);
    assert(c.link("channel").lifetime_admitted>admitted);
    assert(c.link("channel").phase==LinkPhase::Advance);
    assert(c.link("channel").segments.at(2).geometry.drop_m==1.0);
    std::cout<<"DFL2_CAUSAL_DRAIN_RESTART_PASS\n";
}
void test_parallel_sharing_and_capacity() {
    auto c=make_core();Geometry geom;
    c.add_finite("dam","hydro:water",curve(110000,18),110000);
    c.add_finite("west","hydro:water",curve(1600,4),0);
    c.add_finite("east","hydro:water",curve(1600,4),0);
    c.add_link("a",gate("a","dam","west"),geom);
    c.add_link("b",gate("b","dam","east"),geom);
    Litres min_dam=110000;
    for(int i=0;i<250;++i) {
        auto rep=c.tick();(void)rep;all(c);
        min_dam=std::min(min_dam,c.reservoir("dam").litres);
    }
    assert(min_dam>=0);
    assert(c.link("a").lifetime_delivered>0);
    assert(c.link("b").lifetime_delivered>0);
    assert(c.reservoir("west").litres<=1600 && c.reservoir("east").litres<=1600);
    auto before=c.reservoir("west").litres;
    assert(before>0);
    c.drain("west",before);
    for(int i=0;i<160;++i){c.tick();all(c);}
    assert(c.reservoir("west").litres>0); // Backpressure released.
    assert(c.ledger("hydro:water").drained==before);
    std::cout<<"DFL2_PARALLEL_BACKPRESSURE_PASS\n";
}
void test_scarce_origin_splits_without_double_debit() {
    auto c=make_core();Geometry geom;
    c.add_finite("scarce","hydro:water",curve(1000,30),1000);
    c.add_finite("left","hydro:water",curve(2000,15),0);
    c.add_finite("right","hydro:water",curve(2000,15),0);
    auto a=gate("left_branch","scarce","left");
    auto b=gate("right_branch","scarce","right");
    a.max_lps=2000;b.max_lps=2000;
    c.add_link("left_branch",a,geom);
    c.add_link("right_branch",b,geom);
    for(int t=0;t<150;++t){
        c.tick();c.audit();
        auto mass=c.ledger("hydro:water");
        assert(mass.initial==1000 && mass.injected==0 && mass.drained==0);
        assert(mass.finite_reservoirs+mass.in_flight==1000);
        assert(c.reservoir("scarce").litres>=0);
        assert(c.link("left_branch").last_head_difference_m<=30.0);
        assert(c.link("right_branch").effective_area_m2>=0);
    }
    assert(c.link("left_branch").lifetime_admitted>0);
    assert(c.link("right_branch").lifetime_admitted>0);
    assert(c.link("left_branch").lifetime_delivered>0);
    assert(c.link("right_branch").lifetime_delivered>0);
    std::cout<<"DFL2_SCARCE_MULTI_EXIT_PASS\n";
}

void test_blocked_link_sleeps_without_losing_owned_mass() {
    auto c=make_core();Geometry geom;
    c.add_finite("source","hydro:water",curve(120000,20),120000);
    c.add_finite("receiver","hydro:water",curve(100,2),0);
    c.add_link("pipe",gate("pipe","source","receiver"),geom);
    bool slept=false;
    for(int i=0;i<250;++i) {
        c.tick();all(c);
        if(c.active_link_count()==0 && c.link("pipe").volume_litres>0) {
            slept=true;break;
        }
    }
    assert(slept);
    assert(c.reservoir("source").activity==Activity::Stable);
    assert(c.reservoir("receiver").activity==Activity::Stable);
    assert(c.link("pipe").phase==LinkPhase::Dormant);
    const auto held=c.link("pipe").volume_litres;
    assert(held>0);
    for(int i=0;i<50;++i) {
        auto r=c.tick();
        assert(r.processed_link_ticks==0 && r.individual_reservoir_ticks==0);
        assert(c.link("pipe").volume_litres==held);
    }
    c.set_portal_open("pipe",false);
    c.drain("receiver",100);
    bool delivered=false;
    for(int i=0;i<100;++i) {
        c.tick();all(c);
        if(c.reservoir("receiver").litres>0){delivered=true;break;}
    }
    assert(delivered);
    assert(c.link("pipe").lifetime_delivered>=100);
    assert(c.ledger("hydro:water").exact());
    std::cout<<"DFL2_BLOCKED_SLEEP_AND_WAKE_PASS\n";
}

void test_fixed_boundaries() {
    auto c=make_core();Geometry geom;
    c.add_fixed_head("ocean_in","hydro:water",19);
    c.add_finite("pond","hydro:water",curve(40000,10),0);
    c.add_fixed_head("ocean_out","hydro:water",-1);
    c.add_link("in",gate("in","ocean_in","pond"),geom);
    c.add_link("out",gate("out","pond","ocean_out", "hydro:water",1),geom);
    for(int i=0;i<180;++i){
        c.tick();all(c);
        auto l=c.ledger("hydro:water");
        assert(l.initial==0);
        assert(l.injected>=l.drained);
        assert(l.finite_reservoirs+l.in_flight==l.injected-l.drained);
    }
    const auto l=c.ledger("hydro:water");
    assert(l.injected>0 && l.drained>0);
    assert(c.reservoir("ocean_in").litres==0 && c.reservoir("ocean_out").litres==0);
    c.set_fixed_head("ocean_in",0);
    c.set_portal_open("in",false);
    for(int i=0;i<160;++i){c.tick();all(c);}
    std::cout<<"DFL2_BOUNDARY_INJECTION_DRAIN_PASS injected="<<l.injected
             <<" drained="<<l.drained<<"\n";
}
void test_viscosity_and_incompatibility() {
    auto c=make_core();Geometry geom;
    c.add_finite("water_dam","hydro:water",curve(),300000);
    c.add_finite("water_out","hydro:water",curve(300000,12),0);
    c.add_finite("lava_dam","hydro:lava",curve(),300000);
    c.add_finite("lava_out","hydro:lava",curve(300000,12),0);
    c.add_link("water",gate("water","water_dam","water_out"),geom);
    c.add_link("lava",gate("lava","lava_dam","lava_out","hydro:lava"),geom);
    assert(c.link("lava").segments[0].travel_ticks >
           c.link("water").segments[0].travel_ticks);
    assert(c.link("lava").segments[0].velocity_mps <
           c.link("water").segments[0].velocity_mps);
    assert(rejects([&]{
        c.add_link("mix",gate("mix","water_dam","lava_out"),geom);
    }));
    assert(rejects([&]{c.inject("lava_dam",1);}));
    for(int i=0;i<70;++i){c.tick();all(c);}
    assert(c.reservoir("water_out").litres>0);
    assert(c.reservoir("lava_out").litres==0);
    assert(c.link("lava").volume_litres>0);
    assert(c.ledger("hydro:water").exact() && c.ledger("hydro:lava").exact());
    std::cout<<"DFL2_WATER_LAVA_DISJOINT_PASS water_delay="
             <<c.link("water").segments[0].travel_ticks<<" lava_delay="
             <<c.link("lava").segments[0].travel_ticks<<"\n";
}
void test_determinism_and_debt() {
    Geometry geom;
    auto build=[&](){
        auto c=make_core(2);
        c.add_finite("source","hydro:water",curve(2000000,40),2000000);
        for(int i=0;i<8;++i){
            Id dest="sink"+std::to_string(i);
            Id id="link"+std::to_string(i);
            c.add_finite(dest,"hydro:water",curve(500000,12),0);
            c.add_link(id,gate(id,"source",dest),geom);
        }
        return c;
    };
    auto a=build(),b=build();
    bool deferred=false;
    for(int t=0;t<240;++t){
        auto ra=a.tick(),rb=b.tick();
        assert(ra.processed_link_ticks<=2 && rb.processed_link_ticks<=2);
        deferred |= ra.pending_link_ticks>0;
        if(t==90){a.set_portal_open("link1",false);b.set_portal_open("link1",false);}
        if(t==140){a.set_portal_open("link1",true);b.set_portal_open("link1",true);}
        all(a);all(b);
        assert(a.ledger("hydro:water").finite_reservoirs ==
               b.ledger("hydro:water").finite_reservoirs);
        assert(a.ledger("hydro:water").in_flight ==
               b.ledger("hydro:water").in_flight);
        for(int i=0;i<8;++i){
            Id id="link"+std::to_string(i);
            assert(a.link(id).local_tick==b.link(id).local_tick);
            assert(a.link(id).volume_litres==b.link(id).volume_litres);
        }
    }
    assert(deferred);
    for(int i=0;i<8;++i)assert(a.link("link"+std::to_string(i)).local_tick>0);
    std::cout<<"DFL2_BOUNDED_SCHEDULER_DETERMINISM_PASS debt="
             <<a.tick().pending_link_ticks<<"\n";
}
void test_fractional_lava_and_fifo_budget() {
    Geometry geom;
    auto lava=make_core();
    lava.add_fixed_head("lava_spring","hydro:lava",40);
    lava.add_finite("lava_receiver","hydro:lava",curve(10000,15),0);
    auto p=gate("lava_trickle","lava_spring","lava_receiver","hydro:lava");
    p.max_lps=1.0; // only 0.05L every 50ms: MUST eventually transfer
    lava.add_link("lava_trickle",p,geom);
    for(int i=0;i<60;++i){lava.tick();lava.audit();}
    assert(lava.link("lava_trickle").lifetime_admitted>=2);
    assert(lava.ledger("hydro:lava").injected>=2);
    assert(lava.ledger("hydro:lava").exact());
    struct LongGeometry : GeometryProvider {
        std::vector<SegmentGeometry> describe(const Id&) const override {
            return {{1000.0,10.0,0.0}};
        }
    } long_geometry;
    auto many=make_core();
    many.add_fixed_head("source","hydro:lava",40);
    many.add_finite("destination","hydro:lava",curve(1000000,15),0);
    auto q=gate("long_pipe","source","destination","hydro:lava");
    q.max_lps=10000;
    many.add_link("long_pipe",q,long_geometry);
    for(int i=0;i<4600;++i)many.tick();
    many.audit();
    const auto& segment=many.link("long_pipe").segments.front();
    assert(segment.fifo.size()==kMaxParcelsPerSegment);
    assert(segment.litres>0);
    assert(many.link("long_pipe").volume_litres==segment.litres);
    assert(many.ledger("hydro:lava").injected==segment.litres);
    std::cout<<"DFL2_FRACTIONAL_LAVA_FIFO_BUDGET_PASS parcels="
             <<segment.fifo.size()<<"\n";
}

void test_dfl21_sill_reproduction() {
    auto c=make_core();Geometry geom;
    c.add_finite("sill_dam","hydro:water",curve(1000,20),501);
    c.add_finite("sill_receiver","hydro:water",curve(100000,20),0);
    auto portal=gate("sill_gate","sill_dam","sill_receiver","hydro:water",10);
    portal.area_m2=100; portal.coefficient=1;portal.max_lps=100000000;
    c.add_link("sill_gate",portal,geom);
    assert(c.reservoir("sill_dam").capacity.volume_at(10)==500);
    c.tick();c.audit();
    // Legacy bug: transfers 250 L although only 1 L is above the opening.
    assert(c.reservoir("sill_dam").litres>=500);
    assert(c.link("sill_gate").last_admitted_litres==1);
    c.set_portal_open("sill_gate",false);
    for(int i=0;i<100;++i) {
        c.tick();c.audit();
        assert(c.reservoir("sill_dam").litres==500);
    }
    assert(c.link("sill_gate").volume_litres==0);
    assert(c.reservoir("sill_receiver").litres==1);
    std::cout<<"DFL21_SILL_BOUND_AND_INFLIGHT_DRAIN_PASS\n";
}

void test_dfl21_multi_sill_head_bands() {
    auto c=make_core(); Geometry g;
    c.add_finite("dam","hydro:water",curve(1000,20),501);
    c.add_finite("high_receiver","hydro:water",curve(100000,30),0);
    c.add_finite("low_receiver","hydro:water",curve(100000,30),0);
    auto high=gate("high","dam","high_receiver","hydro:water",10);
    auto low=gate("low","dam","low_receiver","hydro:water",9);
    high.area_m2=100;low.area_m2=100;
    high.coefficient=1;low.coefficient=1;
    high.max_lps=100000000;low.max_lps=100000000;
    c.add_link("high",high,g);
    c.add_link("low",low,g);
    c.tick();c.audit();
    const auto hi=c.link("high").last_admitted_litres;
    const auto lo=c.link("low").last_admitted_litres;
    assert(hi>=0 && hi<=1);
    assert(lo>0 && lo<=51);
    assert(hi+lo==51);
    assert(c.reservoir("dam").litres==450);
    assert(c.ledger("hydro:water").in_flight==51);
    assert(c.reservoir("high_receiver").litres==0);
    assert(c.reservoir("low_receiver").litres==0);
    // Once the head drops below both openings, the water already in transit
    // must still arrive after its causal delay without another source debit.
    const auto admitted_total=c.link("high").lifetime_admitted+
                              c.link("low").lifetime_admitted;
    for(int i=0;i<100;++i) {
        c.tick();c.audit();
        assert(c.reservoir("dam").litres==450);
        assert(c.link("high").lifetime_admitted+
               c.link("low").lifetime_admitted==admitted_total);
    }
    assert(c.link("high").volume_litres==0 && c.link("low").volume_litres==0);
    assert(c.reservoir("high_receiver").litres+
           c.reservoir("low_receiver").litres==51);
    std::cout<<"DFL21_DIFFERENT_SILLS_BANDS_PASS high="<<hi<<" low="<<lo<<"\n";
}
void test_dfl21_order_independent_fairness() {
    Geometry g;
    auto make=[&](bool reversed) {
        auto c=make_core();
        c.add_finite("source","hydro:water",curve(1000,20),3);
        c.add_finite("west","hydro:water",curve(1000000000,1),0);
        c.add_finite("east","hydro:water",curve(1000000000,1),0);
        auto w=gate(reversed?"z":"a","source","west","hydro:water",0);
        auto e=gate(reversed?"a":"z","source","east","hydro:water",0);
        // Equal hydraulic requests competing for exactly 3 integer litres.
        w.area_m2=0.2;e.area_m2=0.2;
        if(reversed) {c.add_link(e.id,e,g);c.add_link(w.id,w,g);}
        else {c.add_link(w.id,w,g);c.add_link(e.id,e,g);}
        return c;
    };
    auto a=make(false),b=make(true);
    for(int i=0;i<40;++i) {
        if(i>0) {a.inject("source",3);b.inject("source",3);}
        auto ra=a.tick(),rb=b.tick();
        a.audit();b.audit();
        assert(ra.admitted==3 && rb.admitted==3);
        assert(a.reservoir("source").litres==0);
        assert(b.reservoir("source").litres==0);
        const auto aw=a.link("a").lifetime_admitted;
        const auto ae=a.link("z").lifetime_admitted;
        const auto bw=b.link("z").lifetime_admitted;
        const auto be=b.link("a").lifetime_admitted;
        assert(std::abs(aw-ae)<=1);
        assert(std::abs(bw-be)<=1);
        assert(std::abs(aw-bw)<=1);
        assert(std::abs(ae-be)<=1);
        assert(a.ledger("hydro:water").initial+a.ledger("hydro:water").injected==
               a.ledger("hydro:water").finite_reservoirs+
               a.ledger("hydro:water").in_flight);
        assert(b.ledger("hydro:water").initial+b.ledger("hydro:water").injected==
               b.ledger("hydro:water").finite_reservoirs+
               b.ledger("hydro:water").in_flight);
    }
    assert(a.link("a").lifetime_admitted==60);
    assert(a.link("z").lifetime_admitted==60);
    std::cout<<"DFL21_ORDER_INDEPENDENT_FAIRNESS_PASS litres=120\n";
}
void test_dfl21_blocked_fractional_residue() {
    Geometry g; auto c=make_core();
    c.add_fixed_head("boundary","hydro:lava",40);
    c.add_finite("lake","hydro:lava",curve(100000,10),0);
    auto p=gate("slow","boundary","lake","hydro:lava",0);
    p.max_lps=1.0;
    c.add_link("slow",p,g);
    for(int i=0;i<7;++i){c.tick();c.audit();}
    assert(c.link("slow").lifetime_admitted==0);
    assert(c.link("slow").discharge_remainder>0.3);
    c.set_portal_open("slow",false);
    for(int i=0;i<100;++i){c.tick();c.audit();}
    assert(c.link("slow").lifetime_admitted==0);
    assert(c.link("slow").discharge_remainder==0);
    c.set_portal_open("slow",true);
    for(int i=0;i<13;++i){c.tick();c.audit();}
    assert(c.link("slow").lifetime_admitted==0); // no blocked credit burst
    for(int i=0;i<8;++i){c.tick();c.audit();}
    assert(c.link("slow").lifetime_admitted>=1);
    std::cout<<"DFL21_BLOCKED_FRACTION_RESET_PASS\n";
}

void test_dfl3_adjacent_fifo_saturation() {
    struct TwoSegments : GeometryProvider {
        std::vector<SegmentGeometry> describe(const Id&) const override {
            return {{1.0,10.0,0.0},{1000.0,10.0,0.0}};
        }
    } path;
    auto core=make_core();
    core.add_fixed_head("source","hydro:water",40);
    core.add_finite("receiver","hydro:water",curve(1000000,15),0);
    auto gate_value=gate("fifo_pair","source","receiver");
    gate_value.max_lps=1000;
    core.add_link("fifo_pair",gate_value,path);
    for(int tick=0;tick<4650;++tick) {
        core.tick();
        core.audit();
        const auto& l=core.link("fifo_pair");
        assert(l.segments[0].litres>=0 && l.segments[1].litres>=0);
        assert(l.segments[1].fifo.size()<=kMaxParcelsPerSegment);
        assert(l.volume_litres==l.segments[0].litres+l.segments[1].litres);
    }
    assert(core.ledger("hydro:water").exact());
    std::cout<<"DFL3_ADJACENT_FIFO_BACKPRESSURE_PASS\n";
}

void test_dfl3_provisional_segmented_front() {
    struct One : GeometryProvider {
        std::vector<SegmentGeometry> describe(const Id&) const override {
            return {{1.0,1.0,0}};
        }
    } first;
    auto c=make_core();
    c.add_finite("source","hydro:water",curve(100000,20),100000);
    c.add_fixed_head("uncertified","hydro:water",-100);
    c.add_finite("receiver","hydro:water",curve(100000,12),0);
    auto p=gate("route","source","uncertified","hydro:water",15.0);
    c.add_link("route",p,first,false);
    assert(!c.link("route").endpoint_certified);
    for(int i=0;i<20;++i) {
        c.tick();c.audit();
        assert(c.link("route").lifetime_delivered==0);
        assert(c.link("route").volume_litres>0);
    }
    auto held=c.link("route").volume_litres;
    c.append_segment("route",{1,1,0});
    for(int i=0;i<15;++i) {
        c.tick();c.audit();
        assert(c.link("route").lifetime_delivered==0);
    }
    c.certify_endpoint("route","receiver");
    assert(c.link("route").endpoint_certified);
    assert(rejects([&]{c.certify_endpoint("route","receiver");}));
    assert(rejects([&]{c.append_segment("route",{1,1,0});}));
    for(int i=0;i<100;++i) {c.tick();c.audit();}
    assert(c.link("route").lifetime_delivered>=held);
    assert(c.reservoir("receiver").litres>0);
    assert(c.ledger("hydro:water").exact());
    std::cout<<"DFL3_PROVISIONAL_FRONT_AND_CERTIFIED_RECEIVER_PASS\n";
}

void test_stable_scaling_and_invalid() {
    auto c=make_core();Geometry geom;
    for(int i=0;i<4000;++i){
        c.add_finite("lake"+std::to_string(i),"hydro:water",curve(1000,1),1000);
    }
    for(int i=0;i<100;++i) {
        auto t=c.tick();
        assert(t.processed_link_ticks==0 && t.individual_reservoir_ticks==0);
    }
    assert(c.reservoir_count()==4000 && c.active_link_count()==0);
    assert(c.ledger("hydro:water").finite_reservoirs==4000000);
    assert(rejects([&]{c.add_finite("bad","hydro:water",curve(100),101);}));
    assert(rejects([&]{c.register_material({"bad",100,0});}));
    Geometry broken;broken.channel={{-1,1,0}};
    assert(rejects([&]{c.add_link("bad",gate("bad","lake0","lake1"),broken);}));
    all(c);
    std::cout<<"DFL2_ZERO_STABLE_TICKS_PASS 4000\n";
}
int main() {
    test_curves();
    test_causal_channel_and_pause();
    test_parallel_sharing_and_capacity();
    test_scarce_origin_splits_without_double_debit();
    test_blocked_link_sleeps_without_losing_owned_mass();
    test_fixed_boundaries();
    test_viscosity_and_incompatibility();
    test_determinism_and_debt();
    test_fractional_lava_and_fifo_budget();
    test_dfl21_sill_reproduction();
    test_dfl21_multi_sill_head_bands();
    test_dfl21_order_independent_fairness();
    test_dfl21_blocked_fractional_residue();
    test_dfl3_adjacent_fifo_saturation();
    test_dfl3_provisional_segmented_front();
    test_stable_scaling_and_invalid();
    std::cout<<"DFL2_CORE_PASS\n";
}
