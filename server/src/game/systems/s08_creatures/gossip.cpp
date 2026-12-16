// Talking to NPCs and asking for creature templates
// (docs/sistemas/08-criaturas-y-pnj.md, decisions 19 and 23, R18).
//
//   CMSG_GOSSIP_HELLO          -> SMSG_GOSSIP_MENU (or SMSG_GOSSIP_FAILED)
//   CMSG_GOSSIP_SELECT_OPTION  -> GossipOptionSelected for the window's owner
//   walking away (> 6 tiles)   -> SMSG_GOSSIP_CLOSE
//   CMSG_CREATURE_QUERY        -> SMSG_CREATURE_QUERY_RESPONSE
#include "game/systems/s08_creatures/creatures.hpp"

#include "common/metrics.hpp"
#include "common/packet.hpp"
#include "common/session.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/world.hpp"

namespace tf::s08 {

namespace {

const char* failure_name(GossipFailure failure) {
    switch (failure) {
        case GossipFailure::GOSSIP_FAILED_NOT_FOUND: return "not_found";
        case GossipFailure::GOSSIP_FAILED_TOO_FAR: return "too_far";
        case GossipFailure::GOSSIP_FAILED_WRONG_FACTION: return "wrong_faction";
        case GossipFailure::GOSSIP_FAILED_DEAD: return "dead";
        case GossipFailure::GOSSIP_FAILED_NPC_BUSY: return "npc_busy";
        case GossipFailure::GOSSIP_FAILED_NO_SERVICE: return "no_service";
        case GossipFailure::GOSSIP_FAILED_INVALID_OPTION: return "invalid_option";
    }
    return "unknown";
}

void send_failed(Session& session, ObjectGuid npc, GossipFailure failure) {
    metrics().increment(std::string("gossip.rejected.") + failure_name(failure));
    Packet packet{Opcode::SMSG_GOSSIP_FAILED, {}};
    packet.payload.write_u64(npc.raw);
    packet.payload.write_u8(static_cast<std::uint8_t>(failure));
    session.send(std::move(packet));
}

Packet close_packet(ObjectGuid npc) {
    Packet packet{Opcode::SMSG_GOSSIP_CLOSE, {}};
    packet.payload.write_u64(npc.raw);
    return packet;
}

}  // namespace

// R18. flag == none: any service (or a gossip menu) is enough.
std::optional<GossipFailure> CreaturesService::check_interaction(const Player& player, const Creature& npc,
                                                                 NpcFlag flag) const {
    const auto* state = state_of(npc);
    if (!state || state->state == AiState::dead || npc.position.map_id != player.position.map_id) {
        return GossipFailure::GOSSIP_FAILED_NOT_FOUND;
    }
    const auto& info = state->tmpl->info;
    const auto code = state->tmpl->faction_code();
    if (code == CreatureFactionCode::hostile || (npc.faction != Faction::none && npc.faction != player.faction)) {
        return GossipFailure::GOSSIP_FAILED_WRONG_FACTION;
    }
    const auto flags = info.npc_flags;
    if (flag == NpcFlag::none ? (flags == 0 && info.gossip_menu_id == 0)
                              : (flags & static_cast<std::uint32_t>(flag)) == 0) {
        return GossipFailure::GOSSIP_FAILED_NO_SERVICE;
    }
    // Only the spirit healer talks to ghosts (07), like WoW.
    bool alive = true;
    if (auto* death = world_.services().get<IDeath>(); death && death->is_ghost(player)) alive = false;
    if (auto* stats = world_.services().get<IUnitStats>(); stats && !stats->is_alive(player)) alive = false;
    const bool spirit_healer = (flags & static_cast<std::uint32_t>(NpcFlag::spirit_healer)) != 0 &&
                               (flag == NpcFlag::none || flag == NpcFlag::spirit_healer);
    if (!alive && !spirit_healer) return GossipFailure::GOSSIP_FAILED_DEAD;
    if (distance(player, npc) > settings_.interact_range) return GossipFailure::GOSSIP_FAILED_TOO_FAR;
    if (state->state != AiState::idle) return GossipFailure::GOSSIP_FAILED_NPC_BUSY;
    return std::nullopt;
}

bool CreaturesService::can_interact(const Player& player, const Creature& npc, NpcFlag flag) const {
    return !check_interaction(player, npc, flag).has_value();
}

bool CreaturesService::rate_limited(std::uint64_t session_id, bool gossip) {
    auto& window = rate_windows_[session_id];
    const auto now = world_.now_ms();
    auto& start = gossip ? window.gossip_start_ms : window.query_start_ms;
    auto& count = gossip ? window.gossip_count : window.query_count;
    if (now - start >= 1000) {
        start = now;
        count = 0;
    }
    if (count >= (gossip ? settings_.gossip_per_second : settings_.query_per_second)) return true;
    ++count;
    return false;
}

void CreaturesService::handle_gossip_hello(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto guid = packet.payload.read_u64();
    if (!player || !guid || packet.payload.remaining() != 0) {
        metrics().increment("gossip.malformed");
        return;
    }
    if (rate_limited(session.id(), true)) {
        metrics().increment("gossip.rate_limited");
        return;
    }
    const ObjectGuid npc_guid{*guid};
    Creature* npc = world_.find_creature(npc_guid);
    if (!npc) {
        send_failed(session, npc_guid, GossipFailure::GOSSIP_FAILED_NOT_FOUND);
        return;
    }
    if (auto failure = check_interaction(*player, *npc, NpcFlag::none)) {
        send_failed(session, npc_guid, *failure);
        return;
    }

    // The menu: one option per service of the NPC, then its gossip_menu.
    const auto& info = state_of(*npc)->tmpl->info;
    auto& open = player->get_or_add<GossipSession>();
    open.npc = npc_guid;
    open.options.clear();
    for (const auto& service : data_.service_options()) {
        if ((info.npc_flags & static_cast<std::uint32_t>(service.flag)) != 0) open.options.push_back(service.option);
    }
    std::string text_key = data_.default_text_key();
    if (const auto* menu = data_.menu(info.gossip_menu_id)) {
        text_key = menu->text_key;
        open.options.insert(open.options.end(), menu->options.begin(), menu->options.end());
    }
    Packet reply{Opcode::SMSG_GOSSIP_MENU, {}};
    reply.payload.write_u64(npc_guid.raw);
    reply.payload.write_string(text_key);
    reply.payload.write_u8(static_cast<std::uint8_t>(open.options.size()));
    for (std::size_t i = 0; i < open.options.size(); ++i) {
        reply.payload.write_u8(static_cast<std::uint8_t>(i));
        reply.payload.write_u8(open.options[i].action);
        reply.payload.write_string(open.options[i].text_key);
    }
    session.send(std::move(reply));
    metrics().increment("gossip.opened");
}

void CreaturesService::handle_gossip_select(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto guid = packet.payload.read_u64();
    const auto index = packet.payload.read_u8();
    if (!player || !guid || !index || packet.payload.remaining() != 0) {
        metrics().increment("gossip.malformed");
        return;
    }
    const ObjectGuid npc_guid{*guid};
    auto* open = player->get<GossipSession>();
    if (!open || open->npc != npc_guid || *index >= open->options.size()) {
        send_failed(session, npc_guid, GossipFailure::GOSSIP_FAILED_INVALID_OPTION);
        return;
    }
    Creature* npc = world_.find_creature(npc_guid);
    const auto failure = npc ? check_interaction(*player, *npc, NpcFlag::none)
                             : std::optional<GossipFailure>(GossipFailure::GOSSIP_FAILED_NOT_FOUND);
    if (failure) {
        send_failed(session, npc_guid, *failure);
        return;
    }
    const auto action = open->options[*index].action;
    metrics().increment("gossip.selected");
    if (action == static_cast<std::uint8_t>(GossipAction::GOSSIP_ACTION_CLOSE)) {
        player->remove<GossipSession>();
        session.send(close_packet(npc_guid));
        return;
    }
    if (action == static_cast<std::uint8_t>(GossipAction::GOSSIP_ACTION_TEXT)) return;  // flavour only
    world_.events().publish(GossipOptionSelected{player->guid(), npc_guid, action});
}

// R18: the window closes past 6 tiles, or when the NPC is gone or busy.
void CreaturesService::close_far_gossips() {
    world_.for_each_player([&](Player& player) {
        auto* open = player.get<GossipSession>();
        if (!open) return;
        Creature* npc = world_.find_creature(open->npc);
        const auto* state = npc ? state_of(*npc) : nullptr;
        const bool keep = state && state->state == AiState::idle && npc->position.map_id == player.position.map_id &&
                          distance(player, *npc) <= settings_.gossip_close_range;
        if (keep) return;
        const auto npc_guid = open->npc;
        player.remove<GossipSession>();
        world_.send_to(player, close_packet(npc_guid));
    });
}

void CreaturesService::handle_creature_query(Session& session, Packet& packet) {
    const auto entry = packet.payload.read_u32();
    if (!entry || packet.payload.remaining() != 0) {
        metrics().increment("creature_query.malformed");
        return;
    }
    if (rate_limited(session.id(), false)) {
        metrics().increment("creature_query.rate_limited");
        return;
    }
    const auto* tmpl = data_.find(*entry);
    Packet reply{Opcode::SMSG_CREATURE_QUERY_RESPONSE, {}};
    reply.payload.write_u32(*entry);
    reply.payload.write_u8(tmpl ? 1 : 0);
    const CreatureInfo empty;
    const CreatureInfo& info = tmpl ? tmpl->info : empty;
    reply.payload.write_string(tmpl ? info.name : "");
    reply.payload.write_string(info.subname);
    reply.payload.write_u8(info.creature_type);
    reply.payload.write_string(info.family);
    reply.payload.write_u8(info.rank);
    reply.payload.write_string(info.sprite_key);
    reply.payload.write_f32(tmpl ? info.combat_radius : 0.0f);
    reply.payload.write_u32(info.npc_flags);
    reply.payload.write_u8(static_cast<std::uint8_t>(tmpl ? tmpl->disposition() : CreatureDisposition::CREATURE_PASSIVE));
    session.send(std::move(reply));
}

}  // namespace tf::s08
