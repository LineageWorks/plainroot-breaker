#include "breaker.hpp"
#include "catalog.hpp"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/rect2.hpp>

#include <algorithm>

namespace plainroot::breaker {
namespace {

using namespace godot;

Vector2 point(Vec value) {
  return Vector2(static_cast<real_t>(value.x), static_cast<real_t>(value.y));
}

class BreakerSimulation final : public RefCounted {
  GDCLASS(BreakerSimulation, RefCounted)

 public:
  enum PlayStatus { SERVE, PLAYING, ADVANCING, LOST, WON };

  void reset(int64_t seed) { simulation_.reset(static_cast<std::uint32_t>(seed)); }
  void serve() { simulation_.serve(); }
  void advance(double delta, double keyboard, double pointer) {
    simulation_.advance(delta, keyboard, pointer);
  }

  int status() const { return static_cast<int>(simulation_.status()); }
  int score() const { return simulation_.score(); }
  int stage() const { return simulation_.stage(); }
  int lives() const { return simulation_.lives(); }
  bool holding_orb() const { return simulation_.holding_orb(); }
  Vector2 board_size() const { return {Simulation::width, Simulation::height}; }

  Dictionary frame() const {
    Dictionary result;
    PackedVector3Array bricks;
    for (const auto& brick : simulation_.bricks()) {
      if (brick.hp != 0)
        bricks.append(Vector3(static_cast<real_t>(brick.bounds.x),
                             static_cast<real_t>(brick.bounds.y),
                             static_cast<real_t>(brick.hp)));
    }
    result["bricks"] = bricks;
    PackedVector2Array orbs;
    for (const auto& orb : simulation_.orbs()) orbs.append(point(orb.position));
    result["orbs"] = orbs;
    Array drops;
    for (const auto& drop : simulation_.drops()) {
      const auto rule = std::ranges::find(pickup_rules, drop.kind, &PickupRule::id);
      if (rule == std::end(pickup_rules)) continue;
      Dictionary item;
      item["position"] = point(drop.position);
      item["sprite"] = rule->sprite;
      drops.append(item);
    }
    result["drops"] = drops;
    PackedVector3Array sparks;
    for (const auto& spark : simulation_.sparks()) {
      sparks.append(Vector3(static_cast<real_t>(spark.position.x),
                           static_cast<real_t>(spark.position.y),
                           static_cast<real_t>(spark.age)));
    }
    result["sparks"] = sparks;
    const auto paddle = simulation_.paddle();
    result["paddle"] = Rect2(point({paddle.x, paddle.y}), point({paddle.width, paddle.height}));
    result["has_held_orb"] = simulation_.holding_orb();
    result["held_position"] = point(simulation_.held_position());
    result["aim"] = point(simulation_.serve_direction());
    result["rail"] = simulation_.rail_active();
    result["rail_y"] = Simulation::rail_y;
    return result;
  }

 protected:
  static void _bind_methods() {
    ClassDB::bind_method(D_METHOD("reset", "seed"), &BreakerSimulation::reset);
    ClassDB::bind_method(D_METHOD("serve"), &BreakerSimulation::serve);
    ClassDB::bind_method(D_METHOD("advance", "delta", "keyboard", "pointer"),
                        &BreakerSimulation::advance);
    ClassDB::bind_method(D_METHOD("status"), &BreakerSimulation::status);
    ClassDB::bind_method(D_METHOD("score"), &BreakerSimulation::score);
    ClassDB::bind_method(D_METHOD("stage"), &BreakerSimulation::stage);
    ClassDB::bind_method(D_METHOD("lives"), &BreakerSimulation::lives);
    ClassDB::bind_method(D_METHOD("holding_orb"), &BreakerSimulation::holding_orb);
    ClassDB::bind_method(D_METHOD("board_size"), &BreakerSimulation::board_size);
    ClassDB::bind_method(D_METHOD("frame"), &BreakerSimulation::frame);
    BIND_CONSTANT(SERVE);
    BIND_CONSTANT(PLAYING);
    BIND_CONSTANT(ADVANCING);
    BIND_CONSTANT(LOST);
    BIND_CONSTANT(WON);
  }

 private:
  Simulation simulation_;
};

void initialize(ModuleInitializationLevel level) {
  if (level == MODULE_INITIALIZATION_LEVEL_SCENE) GDREGISTER_CLASS(BreakerSimulation);
}

void terminate(ModuleInitializationLevel) {}

}  // namespace
}  // namespace plainroot::breaker

extern "C" GDExtensionBool GDE_EXPORT plainroot_breaker_library_init(
    GDExtensionInterfaceGetProcAddress get_proc_address,
    GDExtensionClassLibraryPtr library,
    GDExtensionInitialization* initialization) {
  godot::GDExtensionBinding::InitObject init(get_proc_address, library, initialization);
  init.register_initializer(plainroot::breaker::initialize);
  init.register_terminator(plainroot::breaker::terminate);
  init.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);
  return init.init();
}
