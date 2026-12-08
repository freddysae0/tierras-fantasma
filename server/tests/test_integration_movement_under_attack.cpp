// Integration (all systems): a player walking while a creature hits it must
// keep moving exactly as the client predicts (one step of 0.2 tiles per input).
// Reported by the client session: corrections of 0.6-1.0 tiles while being hit.
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s21_movement/tests/movement_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <cmath>
#include <iostream>

using namespace tf;
using namespace tf::test::s21;

TF_TEST(integration_walking_while_being_hit_matches_the_prediction) {
    test::TestWorld tw({"*"});
    auto* terrain = tw.world().services().get<ITerrain>();
    TF_CHECK(terrain != nullptr);
    if (!terrain) return;
    const auto start = terrain->start_location(1);
    TF_CHECK(start.has_value());
    if (!start) return;

    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", start->x, start->y);
    tw.tick();
    client.take_received();

    auto* creatures = tw.world().services().get<ICreatures>();
    auto* combat = tw.world().services().get<ICombat>();
    Position wolf_at = player.position;
    wolf_at.x += 1.0f;
    Creature* wolf = creatures ? creatures->spawn(1, wolf_at) : nullptr;
    TF_CHECK(wolf != nullptr);
    if (!wolf || !combat) return;
    combat->start_attack(*wolf, player);

    float expected_x = player.position.x;
    int mismatches = 0;
    int acks_seen = 0;
    for (std::uint32_t seq = 1; seq <= 60; ++seq) {
        send_input(client, seq, 7);  // west, away from the wolf (it follows and keeps hitting)
        tw.tick();
        for (const auto& packet : client.take_received()) {
            if (packet.opcode != Opcode::SMSG_MOVE_ACK) continue;
            const auto ack = read_ack(packet);
            ++acks_seen;
            const float step = ack.x - expected_x;
            if (std::abs(step + 0.2f) > 0.001f && std::abs(step) > 0.001f) {
                ++mismatches;
                std::cerr << "    seq " << ack.sequence << ": x " << ack.x << " (step " << step << ", speed "
                          << ack.speed << ")\n";
            }
            expected_x = ack.x;
        }
    }
    TF_CHECK_EQ(mismatches, 0);
    TF_CHECK(acks_seen >= 55);
}
