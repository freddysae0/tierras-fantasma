// Exploring a named place and the areas of a quest on the map
// (docs/sistemas/16, R15 and "Zonas en el mapa").
#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s16_quests/tests/fakes.hpp"
#include "tests/tf_test.hpp"

#include <cmath>

using namespace tf;
using namespace tf::s16;
using namespace tf::s16::test;

namespace {

constexpr std::uint32_t kPlaceQuest = 9060, kBadPlaceQuest = 9061;
constexpr std::uint32_t kDilemma = 9062, kOneWay = 9063, kOtherWay = 9064;  // either of them gives what the first asks for

// One place, "town_test", 20 x 20 tiles around (100, 100).
class OnePlace final : public ITerrain {
public:
    TerrainInfo at(std::uint32_t, float, float) const override { return {}; }
    bool is_walkable(std::uint32_t, float, float) const override { return true; }
    std::uint64_t seed(std::uint32_t) const override { return 1; }
    std::optional<PointOfInterest> place(std::string_view key) const override {
        if (key != "town_test") return std::nullopt;
        PointOfInterest poi;
        poi.poi_id = 131;
        poi.kind = PoiKind::town;
        poi.x = poi.y = 100.0f;
        poi.key = "town_test";
        return poi;
    }
    std::optional<PointOfInterest> place_at(std::uint32_t, float x, float y, float margin) const override {
        const bool in = std::fabs(x - 100.0f) <= 10.0f + margin && std::fabs(y - 100.0f) <= 10.0f + margin;
        return in ? place("town_test") : std::nullopt;
    }
};

// The wolves live in two woods; the herb is in the pockets of the 9202.
class PlacedCreatures final : public ICreatures {
public:
    mutable CreatureInfo scratch;
    const CreatureInfo* info(std::uint32_t entry) const override {
        if (entry == 9999) return nullptr;
        scratch.entry = entry;
        scratch.loot_id = entry == 9202 ? 50 : 0;
        return &scratch;
    }
    Creature* spawn(std::uint32_t, const Position&) override { return nullptr; }
    void despawn(ObjectGuid) override {}
    bool has_npc_flag(const Creature&, NpcFlag) const override { return true; }
    std::vector<std::uint32_t> entries() const override { return {kWolf, 9202, kGiver}; }
    std::vector<Position> spawn_positions(std::uint32_t entry) const override {
        auto at = [](float x, float y) { return Position{0, x, y, Facing::south}; };
        if (entry == kWolf) return {at(500, 500), at(520, 500), at(50, 0), at(60, 0)};
        if (entry == 9202) return {at(200, 0)};
        if (entry == kGiver) return {at(900, 900), at(1, 0)};  // in every town: the closest one counts
        if (entry == kEnder) return {at(0, 30)};
        if (entry == kTalkNpc) return {at(0, 40)};
        return {};
    }
};

class HerbLoot final : public ILoot {
public:
    std::vector<LootItem> roll(std::uint32_t, std::uint64_t) const override { return {}; }
    void grant(Player&, const std::vector<LootItem>&, std::uint64_t) override {}
    bool can_drop(std::uint32_t table, std::uint32_t item) const override { return table == 50 && (item == kHerb || item == kQuestItem); }
};

struct PlaceWorld {
    PlaceWorld() : tw({"s16_quests"}, fixture_config("")) {
        auto& services = tw.world().services();
        services.provide<ITerrain>(std::make_shared<OnePlace>());
        services.provide<ICreatures>(std::make_shared<PlacedCreatures>());
        services.provide<ILoot>(std::make_shared<HerbLoot>());
        tw.tick();
    }
    QuestService& quests() { return *static_cast<QuestService*>(tw.world().services().get<IQuests>()); }
    Creature& npc(std::uint32_t entry, float x, float y) {
        auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, tw.world().next_counter(GuidType::creature)));
        creature->entry = entry;
        creature->position = {0, x, y, Facing::south};
        return tw.world().add_creature(std::move(creature));
    }
    tf::test::TestWorld tw;
};

struct AreaRow { int objective; float x, y, radius; };

std::vector<AreaRow> read_areas(const std::optional<Packet>& packet, std::uint32_t quest_id) {
    std::vector<AreaRow> out;
    TF_CHECK(packet.has_value());
    if (!packet) return out;
    auto b = payload_of(*packet);
    TF_CHECK_EQ(b.read_u32().value_or(0), quest_id);
    const int count = b.read_u8().value_or(0);
    for (int i = 0; i < count; ++i) {
        const int objective = b.read_u8().value_or(0);
        TF_CHECK_EQ(b.read_u32().value_or(9), 0u);
        const float x = b.read_f32().value_or(0), y = b.read_f32().value_or(0), radius = b.read_f32().value_or(-1);
        out.push_back({objective, x, y, radius});
    }
    TF_CHECK_EQ(b.remaining(), 0u);
    return out;
}

}  // namespace

TF_TEST(s16_explore_a_place_by_its_key) {
    PlaceWorld w;
    TF_CHECK(w.quests().catalog().find(kPlaceQuest)->enabled);
    TF_CHECK(!w.quests().catalog().find(kBadPlaceQuest)->enabled);  // R5: that place does not exist
    auto client = w.tw.connect();
    Player& player = w.tw.spawn_player(client);
    Creature& giver = w.npc(kGiver, 1, 0);
    TF_CHECK(w.quests().accept(player, giver, kPlaceQuest) == QuestResult::QUEST_RESULT_ACCEPTED);
    const auto* entry = w.quests().progress(player).find(kPlaceQuest);
    w.tw.world().events().publish(PlaceEntered{player.guid(), "town_other", 7, true});
    TF_CHECK_EQ(entry->progress[0], 0u);
    w.tw.world().events().publish(RegionDiscovered{player.guid(), 0, 1});  // target 0 is not a region
    TF_CHECK_EQ(entry->progress[0], 0u);
    w.tw.world().events().publish(PlaceEntered{player.guid(), "town_test", 131, false});  // already known: it counts
    TF_CHECK_EQ(entry->progress[0], 1u);
    TF_CHECK(entry->status == QuestState::QUEST_COMPLETE);
}

TF_TEST(s16_explore_a_place_counts_if_you_are_already_there) {
    PlaceWorld w;
    auto client = w.tw.connect();
    Player& player = w.tw.spawn_player(client, {.position = {0, 100, 101, Facing::south}});
    Creature& giver = w.npc(kGiver, 101, 101);
    TF_CHECK(w.quests().accept(player, giver, kPlaceQuest) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(w.quests().progress(player).find(kPlaceQuest)->status == QuestState::QUEST_COMPLETE);
}

TF_TEST(s16_quest_areas_say_where_each_objective_is) {
    PlaceWorld w;
    auto client = w.tw.connect();
    Player& player = w.tw.spawn_player(client);
    Creature& giver = w.npc(kGiver, 1, 0);
    TF_CHECK(w.quests().accept(player, giver, 9001) == QuestResult::QUEST_RESULT_ACCEPTED);  // kill wolves
    auto areas = read_areas(client.expect(Opcode::SMSG_QUEST_AREAS), 9001);
    TF_CHECK_EQ(areas.size(), 3u);
    if (areas.size() == 3) {
        TF_CHECK(areas[0].objective == 0 && areas[0].x == 55.0f && areas[0].radius >= 5.0f);  // the closest wood first
        TF_CHECK(areas[1].objective == 0 && areas[1].x == 510.0f && areas[1].y == 500.0f);
        TF_CHECK(areas[2].objective == 255 && areas[2].x == 1.0f && areas[2].radius == 0.0f);  // the closest giver
    }
    w.quests().progress(player).rewarded[9001] = 1;
    TF_CHECK(w.quests().accept(player, giver, 9002) == QuestResult::QUEST_RESULT_ACCEPTED);  // collect herbs
    areas = read_areas(client.expect(Opcode::SMSG_QUEST_AREAS), 9002);
    TF_CHECK_EQ(areas.size(), 2u);
    if (!areas.empty()) TF_CHECK(areas[0].x == 200.0f && areas[0].radius > 0.0f);
    TF_CHECK(w.quests().accept(player, giver, kPlaceQuest) == QuestResult::QUEST_RESULT_ACCEPTED);
    areas = read_areas(client.expect(Opcode::SMSG_QUEST_AREAS), kPlaceQuest);
    if (!areas.empty()) TF_CHECK(areas[0].x == 100.0f && areas[0].radius == 0.0f);

    // And again for the whole log on entering the world.
    client.take_received();
    w.tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    TF_CHECK_EQ(client.count(Opcode::SMSG_QUEST_AREAS), 3u);
}

// The dilemma of a prologue: the map says who to talk to, not the strong
// creature that also has it, which is only for whoever loses it afterwards.
TF_TEST(s16_quest_areas_of_a_dilemma_are_the_people_to_choose_from) {
    PlaceWorld w;
    auto client = w.tw.connect();
    Player& player = w.tw.spawn_player(client);
    Creature& giver = w.npc(kGiver, 1, 0);
    TF_CHECK(w.quests().accept(player, giver, kDilemma) == QuestResult::QUEST_RESULT_ACCEPTED);
    auto areas = read_areas(client.expect(Opcode::SMSG_QUEST_AREAS), kDilemma);
    TF_CHECK_EQ(areas.size(), 3u);
    if (areas.size() == 3) {
        TF_CHECK(areas[0].objective == 0 && areas[0].y == 40.0f && areas[0].radius == 0.0f);
        TF_CHECK(areas[1].objective == 0 && areas[1].y == 30.0f && areas[1].radius == 0.0f);
    }
    w.quests().progress(player).rewarded[kOneWay] = 1;
    client.take_received();
    w.tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    areas = read_areas(client.expect(Opcode::SMSG_QUEST_AREAS), kDilemma);
    TF_CHECK_EQ(areas.size(), 2u);
    if (!areas.empty()) TF_CHECK(areas[0].x == 200.0f && areas[0].radius > 0.0f);
}
