// The part of the creature data that makes them more than a melee swing:
// spells, boss scripts and patrols ("Habilidades de criatura y guiones de jefe"
// and "Patrullas" of docs/sistemas/08-criaturas-y-pnj.md).
#include "game/core/content.hpp"
#include "game/systems/s08_creatures/creature_data.hpp"

#include <algorithm>
#include <utility>

namespace tf::s08 {

using nlohmann::json;

bool read_content_files(ContentStore& content, ContentFiles& files) {
    const std::pair<const char*, json*> sources[] = {
        {"s08_creatures/creature_templates.json", &files.templates}, {"s08_creatures/creature_ranks.json", &files.ranks},
        {"s08_creatures/creature_damage.json", &files.damage},       {"s08_creatures/gossip_menus.json", &files.gossip},
        {"s08_creatures/creature_spawns.json", &files.spawns},       {"s06_spells/trainers.json", &files.trainers}};
    bool complete = true;
    for (const auto& [path, target] : sources) {
        if (auto data = content.load_merged(path)) *target = std::move(*data);
        else complete = false;
    }
    for (const auto& path : content.list("s06_spells/spells")) {
        if (auto data = content.load_merged(path)) files.spells.push_back(std::move(*data));
        else complete = false;
    }
    const std::string folder = "s08_creatures/scripts";
    for (const auto& path : content.list(folder)) {
        const std::string key = path.substr(folder.size() + 1, path.size() - folder.size() - 1 - std::string(".json").size());
        if (auto data = content.load_merged(path)) files.scripts[key] = std::move(*data);
        else complete = false;
    }
    return complete;
}

// What the AI has to know about a spell of 06 to use it well. The rest (cost,
// effects, interrupts) is 06's business.
void CreatureData::load_spell_facts(const std::vector<json>& files) {
    for (const auto& file : files) {
        for (const auto& row : file.value("spells", json::array())) {
            SpellFacts facts;
            facts.range = row.value("range", 0.0f);
            const auto target = row.value("target_type", std::string("SELF"));
            facts.on_enemy = target == "ENEMY";
            facts.on_self = target == "SELF";
            const auto attributes = row.value("attributes", json::array());
            const bool harmful = std::find(attributes.begin(), attributes.end(), "NEGATIVE") != attributes.end();
            for (const auto& effect : row.value("effects", json::array())) {
                if (harmful && facts.on_self) facts.radius = std::max(facts.radius, effect.value("radius", 0.0f));
            }
            spell_facts_[row.value("spell_id", 0u)] = facts;
        }
    }
}

const SpellFacts* CreatureData::spell_facts(std::uint32_t spell_id) const {
    auto it = spell_facts_.find(spell_id);
    return it == spell_facts_.end() ? nullptr : &it->second;
}

void CreatureData::load_scripts(const std::map<std::string, json>& files, std::vector<std::string>& errors) {
    ScriptReferences references;
    references.creature = [this](std::uint32_t entry) { return find(entry) != nullptr; };
    if (!spell_facts_.empty()) references.spell = [this](std::uint32_t id) { return spell_facts(id) != nullptr; };
    for (const auto& [key, data] : files) {
        if (auto script = parse_script(key, data, references, errors)) scripts_.emplace(key, std::make_shared<const BossScript>(std::move(*script)));
    }
    for (auto& [entry, t] : templates_) {
        const std::string at = "creature " + std::to_string(entry) + ": ";
        if (!t.script_key.empty()) {
            auto it = scripts_.find(t.script_key);
            if (it != scripts_.end()) t.script = it->second;
            else if (!files.contains(t.script_key)) errors.push_back(at + "there is no script " + t.script_key + ".json in s08_creatures/scripts");
        }
        for (std::size_t i = 0; i < t.spells.size(); ++i) {
            const auto& spell = t.spells[i];
            const std::string where = at + "spells[" + std::to_string(i) + "]: ";
            if (!spell.phase.empty() && !t.script) errors.push_back(where + "phase needs a script");
            else if (!spell.phase.empty() && !t.script->phase(spell.phase)) errors.push_back(where + "the script has no phase '" + spell.phase + "'");
            if (spell_facts_.empty()) continue;  // tests that load no spells
            const auto* facts = spell_facts(spell.spell_id);
            if (facts && facts->on_enemy && t.preferred_range > 0 && facts->range > 2.0f) t.casts_from_afar = true;
            if (!facts) {
                errors.push_back(where + "there is no spell " + std::to_string(spell.spell_id) + " in s06_spells/spells");
            } else if (facts->on_self != (spell.target == SpellTarget::self)) {
                errors.push_back(where + "a spell with target_type SELF goes with target self, and the others do not");
            } else if (facts->on_enemy && spell.target == SpellTarget::lowest_ally) {
                errors.push_back(where + "a spell with target_type ENEMY cannot go to lowest_ally");
            }
        }
    }
}

void CreatureData::read_abilities(const json& row, CreatureTemplate& t, const std::string& at, std::vector<std::string>& errors) {
    t.script_key = row.value("script", std::string());
    t.keep_distance = row.value("keep_distance", false);
    t.stationary = row.value("stationary", false);
    if (t.keep_distance && t.preferred_range <= 0) errors.push_back(at + "keep_distance needs preferred_range");
    if (row.contains("immune_to")) t.immune = read_immunities(row.at("immune_to"), at, errors);
    const auto spells = row.value("spells", json::array());
    for (std::size_t i = 0; i < spells.size(); ++i) {
        const auto& s = spells[i];
        const std::string where = at + "spells[" + std::to_string(i) + "]: ";
        CreatureSpell spell;
        spell.spell_id = s.at("spell_id").get<std::uint32_t>();
        spell.cooldown_ms = s.at("cooldown_ms").get<std::uint32_t>();
        spell.initial_ms = s.value("initial_ms", 0u);
        const auto target = parse_spell_target(s.value("target", std::string("victim")));
        if (!target) errors.push_back(where + "target must be victim, random, farthest, self or lowest_ally");
        spell.target = target.value_or(SpellTarget::victim);
        const int below = s.value("below_health_pct", 100);
        if (below < 1 || below > 100) errors.push_back(where + "below_health_pct must be between 1 and 100");
        spell.below_health_pct = static_cast<std::uint8_t>(std::clamp(below, 1, 100));
        spell.phase = s.value("phase", std::string());
        static const char* const known[] = {"spell_id", "cooldown_ms", "initial_ms", "target", "below_health_pct", "phase", "notes"};
        for (const auto& [key, value] : s.items()) {
            if (std::find(std::begin(known), std::end(known), key) == std::end(known)) errors.push_back(where + "unknown field " + key);
        }
        t.spells.push_back(std::move(spell));
    }
}

std::uint32_t CreatureData::read_immunities(const json& list, const std::string& at, std::vector<std::string>& errors) {
    static const std::map<std::string, std::uint32_t> table = {
        {"STUN", immune_to::stun}, {"ROOT", immune_to::root}, {"FEAR", immune_to::fear}, {"INCAPACITATE", immune_to::incapacitate},
        {"SILENCE", immune_to::silence}, {"SLOW", immune_to::slow}, {"SLEEP", immune_to::sleep}};
    std::uint32_t mask = 0;
    for (const auto& code : list) {
        auto it = table.find(code.get<std::string>());
        if (it == table.end()) errors.push_back(at + "immune_to: there is no '" + code.get<std::string>() + "' (STUN, ROOT, FEAR, INCAPACITATE, SILENCE, SLOW, SLEEP)");
        else mask |= it->second;
    }
    return mask;
}

void CreatureData::read_patrol(const json& row, PatrolPlan& plan, std::string& problem) {
    if (!row.contains("patrol")) return;
    const auto& node = row.at("patrol");
    const auto mode = node.value("mode", std::string("LOOP"));
    if (mode != "LOOP" && mode != "PING_PONG") problem = "patrol mode must be LOOP or PING_PONG";
    plan.loop = mode == "LOOP";
    for (const auto& p : node.at("points")) {
        PatrolPlan::Point point;
        point.mark = p.value("mark", std::string());
        point.place = p.value("place", std::string());
        point.dx = p.value("dx", 0.0f);
        point.dy = p.value("dy", 0.0f);
        point.wait_ms = p.value("wait_ms", 0u);
        if (point.mark.empty() && !p.contains("dx") && !p.contains("dy")) problem = "a patrol point is a mark, or dx and dy from the anchor";
        plan.points.push_back(std::move(point));
    }
    if (plan.points.empty()) problem = "a patrol needs points";
}

}  // namespace tf::s08
