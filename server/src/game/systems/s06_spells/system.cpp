// Factory and installation of system 06 · Habilidades, talentos y auras.
//
// Content (server/data/s06_spells/):
//   spells/*.json    spell templates ({"spells": [...], "talents": [...]}), one file per class + racials
//   trainers.json    class trainers (npc_trainer_spell): what each one teaches and its price;
//                    class_id 0 = teaches every class with the class lists (S52)
//   texts_es.json    names and descriptions of every spell (spell_template_locale, R23)
#include "common/log.hpp"
#include "game/core/system.hpp"
#include "game/systems/s06_spells/spells.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf {
namespace {

// R1, R2, R23: loads and validates every spell; false = the server does not start.
std::optional<spells::SpellBook> load_book(World& world) {
    spells::SpellBook book;
    std::vector<std::string> problems;
    auto& content = world.content();
    const std::size_t errors_before = content.errors().size();  // only this system's load errors count
    const auto files = content.list("s06_spells/spells");
    if (files.empty()) problems.push_back("no spell files in s06_spells/spells");
    for (const auto& file : files) {
        if (auto json = content.load(file)) book.add_file(*json, problems);
    }
    if (auto trainers = content.load("s06_spells/trainers.json")) book.add_trainers(*trainers, problems);
    for (auto& problem : book.validate()) problems.push_back(std::move(problem));
    if (auto texts = content.load("s06_spells/texts_es.json")) {
        for (const auto& [id, spell] : book.all()) {
            const auto key = std::to_string(id);
            if (!texts->contains(key) || !(*texts)[key].contains("name")) problems.push_back("spell " + key + ": no name in texts_es.json");
        }
    }
    for (std::size_t i = errors_before; i < content.errors().size(); ++i) problems.push_back(content.errors()[i]);
    for (const auto& problem : problems) log::error("content.spell_invalid", {{"problem", problem}});
    if (!problems.empty()) return std::nullopt;
    return book;
}

class SpellsSystem final : public System {
public:
    std::string_view name() const override { return "s06_spells"; }

    bool install(World& world) override {
        auto book = load_book(world);
        if (!book) return false;
        const auto& config = world.config();
        spells::SpellsSettings settings;
        settings.talent_change_cooldown_ms = static_cast<std::uint32_t>(config.get_int("Spells.TalentChangeCooldownMs", 30000));
        settings.dr_reset_ms = static_cast<std::uint32_t>(config.get_int("Spells.DiminishingResetMs", 18000));
        settings.pvp_max_control_ms = static_cast<std::uint32_t>(config.get_int("Spells.PvpMaxControlMs", 8000));
        settings.trainer_range = static_cast<std::uint32_t>(config.get_int("Spells.TrainerRange", 5));
        settings.casts_per_second = static_cast<std::uint32_t>(config.get_int("Spells.CastsPerSecond", 10));
        settings.save_aura_min_remaining_ms = static_cast<std::uint32_t>(config.get_int("Spells.SaveAuraMinRemainingMs", 30000));
        settings.random_seed = static_cast<std::uint32_t>(config.get_int("Spells.RandomSeed", 0));

        spells_ = std::make_shared<spells::Spells>(world, std::move(*book), settings);
        world.services().provide<ISpells>(spells_);
        spells_->subscribe_events();
        spells_->register_handlers();
        spells_->register_character_part();
        log::info("spells.loaded", {{"spells", spells_->book().size()}, {"talents", spells_->book().talents().size()}});
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds /*elapsed*/) override { spells_->update(); }

private:
    std::shared_ptr<spells::Spells> spells_;
};

}  // namespace

namespace systems {
std::unique_ptr<System> make_s06_spells() { return std::make_unique<SpellsSystem>(); }
}  // namespace systems

}  // namespace tf
