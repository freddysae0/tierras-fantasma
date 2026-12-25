// System 16 · Misiones y reputación (docs/sistemas/16-misiones-y-reputacion.md).
//
// install() loads the reputation data and the quest templates
// (server/data/s16_quests/), provides IReputation and IQuests, registers
// both CharacterParts, the opcodes 0x10xx and the events that move the
// objectives forward. The validation against 08 and 09 runs on the first tick.
#include "common/log.hpp"
#include "game/core/content_schema.hpp"
#include "game/core/contracts/s16_quests.hpp"
#include "game/core/system.hpp"
#include "game/systems/s16_quests/quest_templates.hpp"
#include "game/systems/s16_quests/quests.hpp"
#include "game/systems/s16_quests/reputation.hpp"
#include "game/world.hpp"

#include <memory>
#include <string>
#include <vector>

namespace tf::s16 {

namespace {

class QuestsSystem final : public System {
public:
    std::string_view name() const override { return "s16_quests"; }

    bool install(World& world) override {
        std::string error;
        ReputationData reputation_data;
        auto rep_json = world.content().load("s16_quests/reputation.json");
        if (!rep_json || !reputation_data.load(*rep_json, error)) {
            log::error("quests.reputation_invalid", {{"error", rep_json ? error : std::string("missing s16_quests/reputation.json")}});
            return false;
        }

        // quests.json + quests/*.json (each zone, its file), and the texts too.
        // Quests.TemplatesFile lets the tests load their own fixture.
        const auto templates_file = world.config().get_string("Quests.TemplatesFile", "s16_quests/quests.json");
        const auto texts_file = world.config().get_string("Quests.TextsFile", "s16_quests/texts.es-ES.json");
        QuestCatalog catalog;
        auto quests_json = world.content().load_merged(templates_file);
        auto texts_json = world.content().load_merged(texts_file);
        static const std::vector<FieldRule> rules = {
            {"id", FieldType::unsigned_integer},
            {"starter_npc", FieldType::unsigned_integer},
            {"ender_npc", FieldType::unsigned_integer},
            {"objectives", FieldType::array},
        };
        if (quests_json && !check_records(world.content(), quests_json->value("quests", nlohmann::json()), rules, templates_file)) {
            return false;
        }
        if (!quests_json || !catalog.load(*quests_json, texts_json ? &*texts_json : nullptr, error)) {
            log::error("quests.templates_invalid", {{"error", quests_json ? error : "missing " + templates_file}});
            return false;
        }
        catalog.validate(reputation_data);

        reputation_ = std::make_shared<ReputationService>(world, std::move(reputation_data));
        quests_ = std::make_shared<QuestService>(world, std::move(catalog), *reputation_, QuestSettings::from(world.config()));
        world.services().provide<IReputation>(reputation_);
        world.services().provide<IQuests>(quests_);
        world.characters().add_part(reputation_->character_part());
        world.characters().add_part(quests_->character_part());
        reputation_->register_handlers();
        reputation_->subscribe_events();
        quests_->register_handlers();
        quests_->subscribe_events();
        quests_->load_preparation();
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds elapsed) override {
        if (quests_) quests_->update(elapsed);
    }

private:
    std::shared_ptr<ReputationService> reputation_;
    std::shared_ptr<QuestService> quests_;
};

}  // namespace

}  // namespace tf::s16

namespace tf::systems {
std::unique_ptr<System> make_s16_quests() { return std::make_unique<s16::QuestsSystem>(); }
}  // namespace tf::systems
