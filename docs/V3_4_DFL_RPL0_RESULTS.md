# Sandbox V3 — RPL0 reservoir/parcel emission checkpoint

Date: 2026-12-01. Scope: RPL0 only in exp/v3-reservoir-parcels.
Base: cc35e4d3c075d832b0a77723e84f2d92e08fe008.
The canonical v3/fluid-layer, main, and retired branches remain unchanged.

## Implementation

- native/src/fluids/rpl0_core.hpp: standalone C++20 namespace sandbox::rpl, with no historical DFL links, reaches, FIFO, route planner, SceneTree or per-parcel RigidBody3D/Node.
- Finite reservoirs own strictly bounded integer litres with monotonic Capacity and computed head. Fixed-head ocean boundaries own zero finite litres; injection enters the accounting ledger.
- Event-activated openings require a caller-supplied revisioned wet-connectivity certificate. Both throat-to-mouth corridor and parcel birth are checked against the caller's authoritative positive SDF; solid, UNKNOWN or stale terrain revisions suspend the emitter without debiting water.
- Orifice discharge: Q = Cd × A × sqrt(2gΔh) cubic metres/second. Overflow discharge: Q = 1.7 × Cw × width × H^(3/2) cubic metres/second. Lower head, downstream backpressure, available volume above sill, flow cap, entity slots and per-step spawn budget throttle emission.
- Decimal litre remainders accrue only at viable outlets. Integer flow blocked by a saturated entity budget is backpressured, not hidden as a second owner or deducted from the source.
- Each new parcel has material, unique ID, integer litres, full 3D initial position and normal-aligned velocity. Initial ellipsoid semi-axes represent exactly its mathematical volume; candidates are subdivided when the opening is too narrow, with conservative SDF birth clearance.
- Source-to-parcel ownership changes once per successful spawn. A focal absorb method transfers complete parcel ownership to a compatible finite receiving reservoir if its capacity permits; absorption does not simulate physical arrival.
- Multiple exits are serviced round-robin and compete for real source litres. Stable reservoirs have zero independent ticks; when there are no active outlets, stepping performs zero SDF or reservoir work. Ledger audits are explicit, per material.
- native/src/fluids/rpl0_static_adapter.hpp reuses ED-DFL StaticRecipe IDs and capacity without importing former transit machinery. Materials retain mod-defined IDs and density/viscosity data.

## Focal verification

- tests/v3/test_rpl0_core.cpp covers lateral, downward, overflow, two competing exits, finite shortage, no-head dormancy, closed/blocked rock, rock between free endpoints, UNKNOWN, stale revision, resumed certification, exact ledger, budget/absorption, fixed-head injection, fractional flow, ellipsoid volume, two material types, and static recipe adapter.
- Local GCC and Clang C++20 focal compilation with -Wall -Wextra -Werror -pedantic: PASS on the local source. The committed version must be verified by GitHub Actions.
- .github/workflows/rpl0-core.yml: branch-scoped GCC Ubuntu and MSVC Windows-2022 testing. Record workflow IDs and final conclusions after execution.

## Limits and next handoff

These tests use a pure deterministic SDF fixture, not a real Voxel Tools integration. The wet_connection_certified flag is an explicit trust boundary: only a future authoritative terrain adapter may set it after proving the opening connects to an existing wet domain. Passing pure fixtures does not certify an actual Godot reservoir opening or gameplay. Unknown terrain is never implicitly free.

Apertures too narrow to release even a safe one-litre parcel remain sealed rather than emitting into rock. Discharge coefficients are approximations, not calibrated fluid dynamics. Parcels do not move under gravity, collide, spread, settle, discover basins or create receivers yet. A later RPL1 can use the Parcel list and absorb accounting interface, but requires separate authorization. Final renderer, terrain integration, persistence, extensive benchmarks, DFL5 and promotion to main are not part of this task.
