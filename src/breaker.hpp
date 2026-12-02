#pragma once

#include <array>
#include <bitset>
#include <cstdint>
#include <random>
#include <vector>

namespace plainroot::breaker {

struct Vec {
  double x = 0;
  double y = 0;
};

struct Rect {
  double x;
  double y;
  double width;
  double height;
};

enum class Pickup {
  none, spread, power_shortage, split, buffer, surge, latch, flux_magnet,
  score_fuse, bridge, ground_rail, pierce, repair_kit, pinch, drag,
  power_boost, signal_loss, brownout,
};

enum class Status { serve, playing, advancing, lost, won };

struct Brick {
  Rect bounds;
  int original_hp;
  int hp;   // -1 is an anchor, 0 is destroyed.
  Pickup featured = Pickup::none;
  bool weighted_drop = false;
};

struct Orb {
  Vec position;
  Vec direction;
  std::bitset<42> pierced{};
};

struct Drop {
  Vec position;
  Pickup kind;
};

struct Spark {
  Vec position;
  double age = 0.0;
};

class Simulation {
 public:
  static constexpr double width = 720;
  static constexpr double height = 744;
  static constexpr double orb_radius = 10;
  static constexpr double rail_y = height - 24;
  static constexpr int starting_lives = 3;

  Simulation();
  void reset(std::uint32_t seed);
  void serve();
  void advance(double seconds, double keyboard, double pointer);

  Status status() const { return status_; }
  int score() const { return score_; }
  int stage() const { return stage_; }
  int lives() const { return lives_; }
  Rect paddle() const;
  Vec held_position() const;
  Vec serve_direction() const;
  bool holding_orb() const { return held_; }
  bool rail_active() const { return rail_; }
  const std::vector<Brick>& bricks() const { return bricks_; }
  const std::vector<Orb>& orbs() const { return orbs_; }
  const std::vector<Drop>& drops() const { return drops_; }
  const std::vector<Spark>& sparks() const { return sparks_; }

 private:
  friend struct SimulationTest;
  void start_stage();
  void tick(double keyboard, double pointer);
  void update_paddle(double keyboard, double pointer);
  void advance_orb(Orb& orb, double speed);
  void collide_bricks(Orb& orb);
  void damage_brick(std::size_t index, int damage, bool direct);
  Pickup choose_drop(const Brick& brick);
  void advance_drops();
  void apply(Pickup pickup);
  void handle_drain();
  void clear_effects();
  double orb_speed() const;

  std::mt19937 random_;
  Status status_ = Status::serve;
  int score_ = 0;
  int stage_ = 1;
  int lives_ = starting_lives;
  int remaining_bricks_ = 0;
  int power_downs_ = 0;
  bool repair_dropped_ = false;
  double paddle_x_ = width / 2;
  double accumulator_ = 0.0;
  double stage_delay_ = 0.0;
  double spread_ = 0.0;
  double pinch_ = 0.0;
  double shortage_ = 0.0;
  double boost_ = 0.0;
  double magnet_ = 0.0;
  double drag_ = 0.0;
  int surge_ = 0;
  int pierce_ = 0;
  int fuse_ = 0;
  int signal_loss_ = 0;
  bool rail_ = false;
  bool buffer_ = false;
  bool latch_ = false;
  bool bridge_ = false;
  bool held_ = true;
  std::vector<Brick> bricks_;
  std::vector<Orb> orbs_;
  std::vector<Drop> drops_;
  std::vector<Spark> sparks_;
};

}  // namespace plainroot::breaker
