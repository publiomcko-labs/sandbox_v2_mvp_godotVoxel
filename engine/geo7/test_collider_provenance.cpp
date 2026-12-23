#include "collider_provenance.hpp"
#include <cassert>
#include <iostream>
using namespace geo7;

int main(){
 Journal<> storage;
 ColliderEpoch epoch{storage.state(),1,1,false,false};
 const ColliderBlockKey key{1,2,3,0};
 ColliderBlockWitness witness(key);
 auto exact=[&](ColliderBlockKey k,uint64_t input,const ColliderEpoch &e){
  return k==key&&input==42&&same_collider_epoch(e,epoch);
 };
 auto build=[&](uint64_t id,ColliderOutput output){
  return ColliderBuildReceipt{key,id,epoch,epoch,epoch,42,true,output};
 };
 auto install=[&](uint64_t id,ColliderOutput output){
  const bool shape=output==ColliderOutput::Shape;
  return ColliderInstallReceipt{key,id,epoch,10,8,shape?21u:0u,shape?31u:0u,2,shape?1u:0u,true,output};
 };
 auto physics=[&](ColliderOutput output){
  const bool shape=output==ColliderOutput::Shape;
  return ColliderPhysicsReceipt{11,8,shape?21u:0u,shape?31u:0u,2,shape?1u:0u,true,true,output};
 };
 const auto shape=ColliderOutput::Shape,empty=ColliderOutput::ExplicitEmpty;
 assert(!witness.current(epoch,physics(shape),exact));
 assert(witness.begin(1,epoch));
 auto wrong=build(1,shape);wrong.after_copy.edit_sequence++;
 assert(!witness.built(wrong,epoch));
 assert(witness.stage()==ColliderStage::Unobserved);
 assert(!witness.begin(1,epoch));
 assert(witness.begin(2,epoch));
 auto incomplete=build(2,shape);incomplete.padded_input_complete=false;
 assert(!witness.built(incomplete,epoch));
 assert(witness.begin(3,epoch));
 assert(!witness.built(build(2,shape),epoch));
 assert(witness.built(build(3,shape),epoch));
 assert(witness.defer(3,epoch));
 assert(!witness.current(epoch,physics(shape),exact));
 assert(!witness.installed(install(2,shape),epoch));
 assert(witness.installed(install(3,shape),epoch));
 auto before_sync=physics(shape);before_sync.sequence=10;
 assert(!witness.current(epoch,before_sync,exact));
 auto wrong_body=physics(shape);++wrong_body.body;
 assert(!witness.current(epoch,wrong_body,exact));
 auto disabled=physics(shape);disabled.active=false;
 assert(!witness.current(epoch,disabled,exact));
 auto unread=physics(shape);unread.observed=false;
 assert(!witness.current(epoch,unread,exact));
 auto other_world=physics(shape);++other_world.world;
 assert(!witness.current(epoch,other_world,exact));
 auto wrong_transform=physics(shape);++wrong_transform.transform;
 assert(!witness.current(epoch,wrong_transform,exact));
 auto wrong_layer=physics(shape);++wrong_layer.layer;
 assert(!witness.current(epoch,wrong_layer,exact));
 assert(!witness.current(epoch,physics(shape),[](auto,auto,const auto &){return false;}));
 assert(witness.current(epoch,physics(shape),exact));
 auto stale=epoch;++stale.edit_sequence;
 assert(!witness.current(stale,physics(shape),exact));
 stale=epoch;++stale.configuration_sequence;
 assert(!witness.current(stale,physics(shape),exact));
 stale=epoch;stale.storage.pending=true;
 assert(!witness.current(stale,physics(shape),exact));
 stale=epoch;stale.storage.identity++;
 assert(!witness.current(stale,physics(shape),exact));

 // New work invalidates old evidence even before it is installed.
 assert(witness.begin(4,epoch));
 assert(!witness.current(epoch,physics(shape),exact));
 assert(!witness.built(build(3,shape),epoch));
 assert(witness.built(build(4,empty),epoch));
 auto not_empty=install(4,empty);not_empty.body=21;
 assert(!witness.installed(not_empty,epoch));
 assert(witness.begin(5,epoch));
 assert(witness.built(build(5,empty),epoch));
 assert(witness.installed(install(5,empty),epoch));
 assert(!witness.current(epoch,physics(shape),exact));
 assert(witness.current(epoch,physics(empty),exact));
 witness.invalidate();
 assert(!witness.current(epoch,physics(empty),exact));

 // Coverage includes every block; no AABB endpoint or coarse LOD shortcut.
 const ColliderBlockBox box{{0,0,0,0},{1,1,1,0}};
 int count=0;
 auto current=[&](){return epoch;};
 assert(cover_lod0_box(box,epoch,true,[&](auto,const auto &){++count;return true;},current));
 assert(count==8);
 assert(!cover_lod0_box(box,epoch,true,[](auto k,const auto &){return k.x==0;},current));
 assert(!cover_lod0_box(box,epoch,false,[](auto,const auto &){return true;},current));
 assert(!cover_lod0_box({{0,0,0,0},{5,1,1,0}},epoch,true,[](auto,const auto &){return true;},current));
 auto changing=epoch;
 assert(!cover_lod0_box(box,epoch,true,[&](auto,const auto &){++changing.edit_sequence;return true;},[&](){return changing;}));
 { Journal<>::Mutation mutation(storage,{0,0,0});auto live=epoch;live.storage=storage.state();
   assert(!same_collider_epoch(epoch,live)); }
 std::cout<<"DOM8C COLLIDER PROVENANCE CORE PASS\n";
}
