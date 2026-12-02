#include "breaker.hpp"
#include "catalog.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <string_view>

namespace plainroot::breaker {
namespace {

constexpr double step = 1.0 / 240.0;
constexpr double paddle_y = 674;
constexpr double paddle_height = 22;
constexpr double clearance = 0.01;
constexpr int columns = 7;

constexpr std::string_view layouts[][6] = {
  {".......", ".11111.", "1111111", "11.1.11", ".11111.", "......."},
  {".......", "22.2.22", "11.1.11", "2222222", ".11.11.", "......."},
  {".......", "2332332", "21...12", "21.A.12", "2111112", "......."},
  {".......", "111A111", "22...22", ".22.22.", "3.111.3", ".11111."},
  {".......", "322.223", "21.A.12", "211.112", "32...23", ".11111."},
  {"..111..", ".23.32.", "21.A.12", "22...22", "3.111.3", ".11111."},
  {"2.333.2", "22.2.22", "1.A.A.1", "321.123", "22...22", ".11111."},
  {"3223223", "23.2.32", "21.A.12", "2A.2.A2", "3111113", ".12221."},
};
static_assert(std::size(layouts) == std::size(stage_rules));

bool contains(Rect rect, Vec point) {
  return point.x >= rect.x && point.x <= rect.x + rect.width &&
         point.y >= rect.y && point.y <= rect.y + rect.height;
}

Rect expanded(Rect rect, double padding) {
  return {rect.x - padding, rect.y - padding,
          rect.width + padding * 2, rect.height + padding * 2};
}

Vec bounce(double proportion) {
  const double angle = std::clamp(proportion, -1.0, 1.0) * 1.05;
  return {std::sin(angle), -std::cos(angle)};
}

Rect brick_bounds(int column, int row) {
  return {12.0 + column * 100, 44.0 + row * 36, 96, 32};
}

bool neighbors(std::size_t a, std::size_t b) {
  const auto first = static_cast<int>(a);
  const auto second = static_cast<int>(b);
  return std::abs(first % columns - second % columns) +
         std::abs(first / columns - second / columns) == 1;
}

}  // namespace

Simulation::Simulation() { reset(0); }

void Simulation::reset(std::uint32_t seed) {
  random_.seed(seed);
  score_ = 0;
  stage_ = 1;
  lives_ = starting_lives;
  repair_dropped_ = false;
  accumulator_ = 0;
  start_stage();
}

void Simulation::start_stage() {
  bricks_.clear();
  orbs_.clear();
  drops_.clear();
  sparks_.clear();
  clear_effects();
  power_downs_ = 0;
  stage_delay_ = 0;
  paddle_x_ = width / 2;
  held_ = true;
  status_ = Status::serve;

  std::vector<std::size_t> drop_cells;
  for (int row = 0; row < 6; ++row) {
    for (int column = 0; column < columns; ++column) {
      const char type = layouts[stage_ - 1][row][column];
      const int hp = type == '.' ? 0 : type == 'A' ? -1 : type - '0';
      if (hp > 0) drop_cells.push_back(bricks_.size());
      bricks_.push_back({brick_bounds(column, row), hp, hp});
    }
  }
  remaining_bricks_ = static_cast<int>(drop_cells.size());
  std::ranges::shuffle(drop_cells, random_);
  const auto& rules = stage_rules[stage_ - 1];
  std::size_t slot = 0;
  for (const auto pickup : rules.featured) {
    if (pickup != Pickup::none && slot < drop_cells.size())
      bricks_[drop_cells[slot++]].featured = pickup;
  }
  for (int count = 0; count < rules.weighted_slots && slot < drop_cells.size(); ++count)
    bricks_[drop_cells[slot++]].weighted_drop = true;
}

void Simulation::clear_effects() {
  spread_ = pinch_ = shortage_ = boost_ = magnet_ = drag_ = 0;
  surge_ = pierce_ = fuse_ = signal_loss_ = 0;
  rail_ = buffer_ = latch_ = bridge_ = false;
}

Rect Simulation::paddle() const {
  const double paddle_width = spread_ > 0 ? 152 : pinch_ > 0 ? 84 : 112;
  return {paddle_x_ - paddle_width / 2, paddle_y, paddle_width, paddle_height};
}

Vec Simulation::held_position() const {
  return {paddle_x_, paddle_y - orb_radius - clearance};
}

Vec Simulation::serve_direction() const {
  const double aim = (paddle_x_ - width / 2) / (width / 2);
  return bounce(std::clamp(0.3 - aim * 1.05, -0.8, 0.8));
}

void Simulation::serve() {
  if (!held_ || (status_ != Status::serve && status_ != Status::playing)) return;
  orbs_.push_back({held_position(), serve_direction()});
  held_ = false;
  status_ = Status::playing;
}

void Simulation::advance(double seconds, double keyboard, double pointer) {
  if (!std::isfinite(seconds) || seconds <= 0 || status_ == Status::lost || status_ == Status::won)
    return;
  accumulator_ += std::min(seconds, 0.25);
  const double movement = std::isfinite(keyboard) ? std::clamp(keyboard, -1.0, 1.0) : 0.0;
  while (accumulator_ >= step && status_ != Status::lost && status_ != Status::won) {
    accumulator_ -= step;
    tick(movement, pointer);
  }
}

void Simulation::tick(double keyboard, double pointer) {
  for (auto& spark : sparks_) spark.age += step;
  std::erase_if(sparks_, [](Spark spark) { return spark.age >= break_seconds; });
  if (status_ == Status::advancing) {
    stage_delay_ -= step;
    if (stage_delay_ <= 0) {
      if (stage_ == static_cast<int>(std::size(stage_rules))) {
        status_ = Status::won;
      } else {
        ++stage_;
        start_stage();
      }
    }
    return;
  }

  update_paddle(keyboard, pointer);
  if (status_ != Status::playing) return;
  for (auto* timer : {&spread_, &pinch_, &shortage_, &boost_, &magnet_, &drag_})
    *timer = std::max(0.0, *timer - step);
  const double speed = orb_speed();
  for (auto& orb : orbs_) advance_orb(orb, speed);
  std::erase_if(orbs_, [](const Orb& orb) { return orb.position.y > height + orb_radius; });
  advance_drops();

  if (remaining_bricks_ == 0) {
    orbs_.clear();
    drops_.clear();
    held_ = false;
    stage_delay_ = 0.42;
    status_ = Status::advancing;
  } else if (orbs_.empty() && !held_) {
    handle_drain();
  }
}

void Simulation::update_paddle(double keyboard, double pointer) {
  const double move = 610.0 * (drag_ > 0 ? 0.75 : 1.0) * step;
  if (keyboard != 0) {
    paddle_x_ += keyboard * move;
  } else if (std::isfinite(pointer) && pointer >= 0) {
    paddle_x_ += std::clamp(pointer - paddle_x_, -move, move);
  }
  const double margin = paddle().width / 2 + 4;
  paddle_x_ = std::clamp(paddle_x_, margin, width - margin);
}

double Simulation::orb_speed() const {
  const double multiplier = shortage_ > 0 ? 0.75 : boost_ > 0 ? 1.2 : 1.0;
  return (410 + (stage_ - 1) * 31) * multiplier;
}

void Simulation::advance_orb(Orb& orb, double speed) {
  const Vec previous = orb.position;
  orb.position.x += orb.direction.x * speed * step;
  orb.position.y += orb.direction.y * speed * step;
  if (orb.position.x < orb_radius || orb.position.x > width - orb_radius) {
    orb.position.x = std::clamp(orb.position.x, orb_radius, width - orb_radius);
    orb.direction.x = -orb.direction.x;
  }
  if (orb.position.y < orb_radius) {
    orb.position.y = orb_radius;
    orb.direction.y = std::abs(orb.direction.y);
  }

  if (orb.direction.y > 0) {
    const auto bar = paddle();
    const double surface = bar.y - orb_radius;
    if (previous.y <= surface && orb.position.y >= surface &&
        std::abs(orb.position.x - paddle_x_) <= bar.width / 2 + orb_radius) {
      if (latch_ && !held_) {
        latch_ = false;
        held_ = true;
        orb.position.y = height + 2 * orb_radius;
        return;
      }
      orb.position.y = surface - clearance;
      orb.direction = bounce((orb.position.x - paddle_x_) / (bar.width / 2));
    } else if (rail_ && previous.y <= rail_y - orb_radius &&
               orb.position.y >= rail_y - orb_radius) {
      rail_ = false;
      orb.position.y = rail_y - orb_radius - clearance;
      orb.direction.y = -std::abs(orb.direction.y);
    }
  }
  collide_bricks(orb);
}

void Simulation::collide_bricks(Orb& orb) {
  for (std::size_t index = 0; index < bricks_.size(); ++index) {
    const auto& brick = bricks_[index];
    const auto obstacle = expanded(brick.bounds, orb_radius);
    if (brick.hp == 0 || !contains(obstacle, orb.position)) {
      orb.pierced.reset(index);
      continue;
    }
    if (orb.pierced.test(index)) continue;

    if (brick.hp > 0) {
      const int damage = surge_ > 0 ? 2 : 1;
      if (surge_ > 0) --surge_;
      damage_brick(index, damage, true);
      if (pierce_ > 0) {
        --pierce_;
        orb.pierced.set(index);
        return;
      }
    }

    const double left = orb.position.x - obstacle.x;
    const double right = obstacle.x + obstacle.width - orb.position.x;
    const double top = orb.position.y - obstacle.y;
    const double bottom = obstacle.y + obstacle.height - orb.position.y;
    if (std::min(left, right) < std::min(top, bottom)) {
      orb.position.x = left < right ? obstacle.x - clearance
                                   : obstacle.x + obstacle.width + clearance;
      orb.direction.x = left < right ? -std::abs(orb.direction.x) : std::abs(orb.direction.x);
    } else {
      orb.position.y = top < bottom ? obstacle.y - clearance
                                   : obstacle.y + obstacle.height + clearance;
      orb.direction.y = top < bottom ? -std::abs(orb.direction.y) : std::abs(orb.direction.y);
    }
    return;
  }
}

void Simulation::damage_brick(std::size_t index, int damage, bool direct) {
  auto& brick = bricks_[index];
  if (brick.hp <= 0) return;
  brick.hp = std::max(0, brick.hp - damage);
  if (brick.hp > 0) return;

  --remaining_bricks_;
  int points = brick_scores[brick.original_hp];
  if (fuse_ > 0) {
    --fuse_;
    points += points / 2;
  } else if (signal_loss_ > 0) {
    --signal_loss_;
    points /= 2;
  }
  score_ += points;
  const Vec center{brick.bounds.x + brick.bounds.width / 2,
                   brick.bounds.y + brick.bounds.height / 2};
  sparks_.push_back({center});
  if (const auto pickup = choose_drop(brick); pickup != Pickup::none)
    drops_.push_back({center, pickup});

  if (direct && bridge_) {
    bridge_ = false;
    for (std::size_t other = 0; other < bricks_.size(); ++other) {
      if (neighbors(index, other)) damage_brick(other, 1, false);
    }
  }
}

Pickup Simulation::choose_drop(const Brick& brick) {
  if (!brick.weighted_drop) return brick.featured;
  const auto& stage = stage_rules[stage_ - 1];
  const bool harmful = power_downs_ < stage.max_power_downs &&
      std::uniform_int_distribution<int>(1, 100)(random_) <= stage.power_down_percent;
  const auto eligible = [this, harmful](const PickupRule& rule) {
    return rule.harmful == harmful && rule.unlock_stage <= stage_ &&
           (rule.id != Pickup::repair_kit || (!repair_dropped_ && lives_ < starting_lives));
  };
  std::array<int, 3> weights{};
  std::array<int, 3> counts{};
  for (const auto& rule : pickup_rules) {
    if (!eligible(rule)) continue;
    weights[rule.rank - 1] = rule.weight;
    ++counts[rule.rank - 1];
  }
  const int total = std::accumulate(weights.begin(), weights.end(), 0);
  if (total == 0) return Pickup::none;
  int rank_roll = std::uniform_int_distribution<int>(0, total - 1)(random_);
  std::size_t rank = 0;
  while (rank_roll >= weights[rank]) rank_roll -= weights[rank++];

  int choice = std::uniform_int_distribution<int>(0, counts[rank] - 1)(random_);
  for (const auto& rule : pickup_rules) {
    if (rule.rank != static_cast<int>(rank + 1) || !eligible(rule)) continue;
    if (choice-- != 0) continue;
    if (harmful) ++power_downs_;
    if (rule.id == Pickup::repair_kit) repair_dropped_ = true;
    return rule.id;
  }
  return Pickup::none;
}

void Simulation::advance_drops() {
  for (auto& drop : drops_) {
    const auto rule = std::ranges::find(pickup_rules, drop.kind, &PickupRule::id);
    if (magnet_ > 0 && rule != std::end(pickup_rules) && !rule->harmful)
      drop.position.x += std::clamp(paddle_x_ - drop.position.x, -170 * step, 170 * step);
    drop.position.y += 205 * step;
    if (contains(expanded(paddle(), 12), drop.position)) {
      apply(drop.kind);
      drop.kind = Pickup::none;
    }
  }
  std::erase_if(drops_, [](const Drop& drop) {
    return drop.kind == Pickup::none || drop.position.y > height + 16;
  });
}

void Simulation::apply(Pickup pickup) {
  switch (pickup) {
    case Pickup::spread: spread_ = 10; pinch_ = 0; break;
    case Pickup::power_shortage: shortage_ = 8; boost_ = 0; break;
    case Pickup::split:
      if (!orbs_.empty() && orbs_.size() + static_cast<int>(held_) < 3) {
        auto extra = orbs_.front();
        const double angle = std::atan2(extra.direction.x, std::abs(extra.direction.y));
        const double offset = angle > 0.0 ? -0.46 : 0.46;
        const double spread = std::clamp(angle + offset, -1.18, 1.18);
        extra.direction = {std::sin(spread), std::copysign(std::cos(spread), extra.direction.y)};
        orbs_.push_back(extra);
      } else if (held_ && orbs_.empty()) {
        const Vec aim = serve_direction();
        orbs_.push_back({held_position(), {-aim.x, aim.y}});
      }
      break;
    case Pickup::buffer: buffer_ = true; break;
    case Pickup::surge: surge_ = 2; break;
    case Pickup::latch: latch_ = true; break;
    case Pickup::flux_magnet: magnet_ = 8; break;
    case Pickup::score_fuse: fuse_ = 5; signal_loss_ = 0; break;
    case Pickup::bridge: bridge_ = true; break;
    case Pickup::ground_rail: rail_ = true; break;
    case Pickup::pierce: pierce_ = 3; break;
    case Pickup::repair_kit: lives_ = std::min(starting_lives, lives_ + 1); break;
    case Pickup::pinch: pinch_ = 6; spread_ = 0; break;
    case Pickup::drag: drag_ = 6; break;
    case Pickup::power_boost: boost_ = 6; shortage_ = 0; break;
    case Pickup::signal_loss: signal_loss_ = 3; fuse_ = 0; break;
    case Pickup::brownout: spread_ = shortage_ = magnet_ = 0; break;
    case Pickup::none: break;
  }
}

void Simulation::handle_drain() {
  if (buffer_) {
    buffer_ = false;
  } else if (--lives_ == 0) {
    status_ = Status::lost;
    return;
  } else {
    drops_.clear();
    clear_effects();
  }
  held_ = true;
  status_ = Status::serve;
}

}  // namespace plainroot::breaker
