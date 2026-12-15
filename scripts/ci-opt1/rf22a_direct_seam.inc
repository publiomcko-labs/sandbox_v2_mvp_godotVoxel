    // RF22A_DIAGNOSTIC_SEAM_BEGIN (disposable build only).
    // Original producer, solver and production forwarding code stay unchanged.
    const char* diag=std::getenv("RF22A_DIAGNOSTIC_ONLY");
    if(diag&&std::string(diag)=="1"&&points.size()==4&&points[0].x==9000000.0f){
        using namespace sandbox::rpl;
        PackedFloat32Array out;
        if(!world||!state_||!state_->core||state_->bound_world!=world->get_instance_id())return out;
        static std::unique_ptr<RevisionedVoxelProbe> held;
        static WorldBootstrap* held_world=nullptr;
        static std::uint64_t held_rev=0;
        const auto rev=state_->core->revision();
        const int mode=static_cast<int>(points[0].y);
        const auto vec=[](const Vector3& v){return Vec3{v.x,v.y,v.z};};
        const auto append=[&](double value){out.append(static_cast<float>(value));};
        const auto verdict=[&](GeometryState v){append(v==GeometryState::Free?1.:v==GeometryState::Solid?-1.:0.);};
        const auto from=vec(points[1]),to=vec(points[2]),axes=vec(points[3]);
        Parcel p;p.half_axes_m=axes;
        RevisionedVoxelProbe fresh(world,rev);
        if(mode==1||mode==2||mode==3||mode==4){
            if(mode==2){held=std::make_unique<RevisionedVoxelProbe>(world,rev);held_world=world;held_rev=rev;}
            if(mode==1||mode==2)verdict(fresh.prove_free_sweep(p,from,to,0.,rev,true));
            else{
                if(!held||held_world!=world)return out;
                verdict(held->prove_free_sweep(p,from,to,0.,mode==3?rev:held_rev,true));
            }
            append(static_cast<double>(rev));append(static_cast<double>(world->get_successful_edits()));
            append(static_cast<double>(held_rev));return out;
        }
        if(mode==8||mode==5){
            // Derive precise sub-mm offsets from the actual quantized
            // lattice's local linear segment, not theoretical SDF values.
            double s0=0.,s1=0.;
            if(!fresh.sample({96.,from.y,from.z},rev,s0)||
               !fresh.sample({97.,from.y,from.z},rev,s1)||s0<=0||s1>=0)return out;
            const double slope=s0-s1;
            const auto edge_at=[&](double gap){return 96.+(s0-gap)/slope;};
            if(mode==8){
                p.half_axes_m={.09,.09,.09};
                for(double gap:{.0022,.0018,.0020005}){
                    const Vec3 pos{edge_at(gap)-p.half_axes_m.x,from.y,from.z};
                    verdict(fresh.prove_free_sweep(p,pos,pos+Vec3{0,-.2,0},0.,rev,true));
                }
                append(s0);append(s1);return out;
            }
            if(!state_->rpl||!state_->rpl_enabled)return out;
            auto& c=state_->rpl->core();
            if(!c.parcels().empty()||!c.audit("hydro:water").exact())return out;
            Opening o;o.id="rf22a:diagnostic-only";o.source=state_->rpl->primary_id();
            o.throat={.25,1.6,.25};o.exit=o.throat;o.outward={0,-1,0};
            o.terrain_revision=rev;o.sill_m=.1;o.area_m2=.15;o.coefficient=.65;
            o.target_parcel_litres=3;o.max_lps=60.;o.wet_connection_certified=true;
            c.add_opening(o);
            // Diagnostic ledger fixture only: debit a real owner, then
            // arrange initial kinematics. Not a test of natural emission.
            auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
            const auto q=c.step(.05,rev,air);c.close_opening(o.id);
            if(q.parcels_spawned!=1||q.emitted_litres!=3||c.parcels().size()!=1||!c.audit("hydro:water").exact())return out;
            auto& owner=const_cast<std::vector<Parcel>&>(c.parcels()).front();
            owner.position_m={edge_at(.0022)-owner.half_axes_m.x,from.y,from.z};
            owner.velocity_mps={0,-4,0};
            owner.energy_head_m=owner.position_m.y+16./(2*gravity_mps2)+.01;
            owner.forward={0,-1,0};
            verdict(fresh.prove_free_sweep(owner,owner.position_m,owner.position_m+Vec3{0,-.22,0},0.,rev,true));
            append(owner.position_m.x);append(owner.position_m.y);append(owner.position_m.z);
            append(owner.half_axes_m.x);append(owner.half_axes_m.y);append(owner.half_axes_m.z);
            append(owner.energy_head_m);append(static_cast<double>(owner.id));append(static_cast<double>(owner.litres));
            return out;
        }
        if(mode==6){
            if(!state_->rpl||state_->rpl->core().parcels().size()!=1)return out;
            const auto& c=state_->rpl->core();const auto& owner=c.parcels().front();
            append(c.audit("hydro:water").exact()?1.:0.);
            append(owner.position_m.x);append(owner.position_m.y);append(owner.position_m.z);
            append(owner.half_axes_m.x);append(owner.half_axes_m.y);append(owner.half_axes_m.z);
            append(owner.energy_head_m);append(static_cast<double>(owner.id));append(static_cast<double>(owner.litres));
            append(owner.velocity_mps.x);append(owner.velocity_mps.y);append(owner.velocity_mps.z);
            return out;
        }
        return out;
    }
    // RF22A_DIAGNOSTIC_SEAM_END.
