#include "breaker.hpp"
#include "catalog.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace plainroot::breaker {

struct SimulationTest {
  static void expect(bool condition, std::string_view detail) {
    if (condition) return;
    std::cerr << detail << '\n';
    std::exit(1);
  }

  static void progression() {
    Simulation game;
    for (int stage = 1; stage <= 8; ++stage) {
      expect(game.stage() == stage, "the eight stages advance in order");
      const auto& rule = stage_rules[stage - 1];
      expect(std::ranges::count(game.bricks(), true, &Brick::weighted_drop) ==
                 rule.weighted_slots, "each stage schedules its weighted slots");
      for (const auto pickup : rule.featured) {
        if (pickup == Pickup::none) continue;
        expect(std::ranges::count(game.bricks(), pickup, &Brick::featured) == 1,
               "each featured drop gets a distinct brick");
      }
      Brick slot{};
      slot.weighted_drop = true;
      const int allowed = rule.max_power_downs;
      for (int i = 0; i < 80; ++i) {
        const auto id = game.choose_drop(slot);
        const auto found = std::ranges::find(pickup_rules, id, &PickupRule::id);
        expect(found != std::end(pickup_rules) && found->unlock_stage <= stage &&
                   id != Pickup::repair_kit, "weighted drops respect unlocks and full lives");
      }
      expect(game.power_downs_ <= allowed, "weighted drops respect the power-down cap");
      game.serve();
      for (std::size_t cell = 0; cell < game.bricks_.size(); ++cell)
        game.damage_brick(cell, 3, true);
      for (int elapsed = 0; elapsed < 48; ++elapsed) game.advance(1.0 / 60, 0, -1);
    }
    expect(game.status() == Status::won && game.lives() == 3 && game.score() > 0,
           "clearing every stage ends a winning run with its score");
  }

  static void effects() {
    Simulation game;
    game.apply(Pickup::spread);
    expect(game.paddle().width == 152, "Spread widens the paddle");
    game.apply(Pickup::pinch);
    expect(game.paddle().width == 84 && game.spread_ == 0.0, "Pinch replaces Spread");
    game.apply(Pickup::power_shortage);
    expect(game.orb_speed() == 410 * 0.75, "Power Shortage slows the orbs");
    game.apply(Pickup::power_boost);
    expect(game.orb_speed() == 410 * 1.2 && game.shortage_ == 0.0,
           "Power Boost replaces Power Shortage");
    game.apply(Pickup::flux_magnet);
    game.apply(Pickup::brownout);
    expect(game.magnet_ == 0.0 && game.boost_ > 0, "Brownout ends beneficial timed effects");
    game.serve();
    game.apply(Pickup::split);
    game.apply(Pickup::split);
    game.apply(Pickup::split);
    expect(game.orbs().size() == 3 && game.orbs()[0].direction.x != game.orbs()[1].direction.x,
           "Split adds a differently angled orb and caps at three");

    game.orbs_.resize(1);
    const auto bar = game.paddle();
    game.orbs_.front() = {{bar.x + bar.width / 2, bar.y - 10.1}, {0, 1}};
    game.apply(Pickup::latch);
    game.advance(1.0 / 60, 0, -1);
    expect(game.holding_orb() && game.orbs().empty() && !game.latch_,
           "Latch holds one orb for a new serve");
    game.serve();
    game.apply(Pickup::ground_rail);
    game.apply(Pickup::buffer);
    game.orbs_.front() = {{15, Simulation::rail_y - 10.1}, {0, 1}};
    game.advance(1.0 / 60, 0, -1);
    expect(game.orbs()[0].direction.y < 0 && game.buffer_ && !game.rail_,
           "Ground Rail rebounds a missed orb before Buffer");
    game.orbs_.front() = {{15, Simulation::height + 12}, {0, 1}};
    game.advance(1.0 / 60, 0, -1);
    expect(game.lives() == 3 && game.status() == Status::serve && !game.buffer_,
           "Buffer saves the last orb without losing a life");
    game.serve();
    game.orbs_.front() = {{15, Simulation::height + 12}, {0, 1}};
    game.advance(1.0 / 60, 0, -1);
    expect(game.lives() == 2 && game.status() == Status::serve,
           "an unprotected drain costs a life");
    game.apply(Pickup::repair_kit);
    game.apply(Pickup::repair_kit);
    expect(game.lives() == 3, "Repair Kit restores up to the starting tally");
  }

  static void collisions() {
    Simulation game;
    game.stage_ = 3;
    game.start_stage();
    const auto anchor = std::ranges::find(game.bricks(), -1, &Brick::hp);
    const auto target = std::ranges::find(game.bricks(), 3, &Brick::hp);
    expect(anchor != game.bricks().end() && target != game.bricks().end(),
           "resistant bricks and anchors appear as stages progress");
    game.apply(Pickup::surge);
    game.apply(Pickup::pierce);
    Orb test{{anchor->bounds.x + 48, anchor->bounds.y + 42}, {0, -1}};
    game.collide_bricks(test);
    expect(test.direction.y > 0 && game.pierce_ == 3 && game.surge_ == 2,
           "anchors bounce without spending damage charges");
    test = {{target->bounds.x + 48, target->bounds.y - 8}, {0, 1}};
    game.collide_bricks(test);
    expect(target->hp == 1 && test.direction.y > 0 && game.pierce_ == 2 && game.surge_ == 1,
           "Pierce and Surge work together");
    game.collide_bricks(test);
    expect(target->hp == 1 && game.pierce_ == 2, "one contact spends only one charge");
    game.apply(Pickup::score_fuse);
    game.damage_brick(static_cast<std::size_t>(target - game.bricks().begin()), 1, true);
    expect(game.score() == 600, "Score Fuse boosts the original 3-hit reward");
    game.apply(Pickup::signal_loss);
    game.apply(Pickup::bridge);
    const auto first = std::ranges::find(game.bricks(), 1, &Brick::hp);
    game.damage_brick(static_cast<std::size_t>(first - game.bricks().begin()), 1, true);
    expect(!game.bridge_ && game.fuse_ == 0 &&
               game.score() >= 650 && game.score() < 800,
           "Bridge clears adjacent damage once and Signal Loss halves the award");
  }
};

}  // namespace plainroot::breaker

int main() {
  plainroot::breaker::SimulationTest::progression();
  plainroot::breaker::SimulationTest::effects();
  plainroot::breaker::SimulationTest::collisions();
}
