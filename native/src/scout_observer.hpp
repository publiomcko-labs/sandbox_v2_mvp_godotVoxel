#pragma once
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>
#include "clean_hydraulics/scout_job.hpp"
#include <memory>
namespace godot {
class ScoutObserver : public RefCounted {
    GDCLASS(ScoutObserver, RefCounted)
    std::unique_ptr<sandbox::clean_hydraulics::ScoutJob> job_;
protected:
    static void _bind_methods();
public:
    bool begin(int64_t source,int64_t mouth,int64_t material,int64_t revision,int64_t generation,Vector3i seed,Vector3 outward,double speed);
    Dictionary step(int64_t revision,int64_t generation,Callable capture,Callable current,Callable retain,int64_t owner);
    void cancel();
};
}
