// GENERADO por tools/protocol/gen.py a partir de shared/protocol/opcodes*.json. No lo edites a mano.
#pragma once

#include <cstdint>

namespace tf {

constexpr std::uint32_t kProtocolVersion = 1;

// Resultado de CMSG_AUTH_LOGON (docs/sistemas/01-cuentas-y-acceso.md, R11-R18). Viaja por nombre en el JSON del authserver HTTPS.
enum class LogonResult : std::uint8_t {
    LOGON_OK = 0,
    LOGON_INVALID_CREDENTIALS = 1,
    LOGON_BANNED = 2,
    LOGON_SUSPENDED = 3,
    LOGON_RATE_LIMITED = 4,
    LOGON_VERSION_INVALID = 5,
    LOGON_SERVER_BUSY = 6,
};

// Estado de un reino en la lista (01-cuentas-y-acceso.md, R20). Viaja por nombre en el JSON del authserver HTTPS.
enum class RealmStatus : std::uint8_t {
    REALM_ONLINE = 0,
    REALM_OFFLINE = 1,
    REALM_FULL = 2,
    REALM_RECOMMENDED = 3,
};

// Población aproximada de un reino (R20). Viaja por nombre en el JSON del authserver HTTPS.
enum class RealmPopulation : std::uint8_t {
    POPULATION_LOW = 0,
    POPULATION_MEDIUM = 1,
    POPULATION_HIGH = 2,
    POPULATION_FULL = 3,
};

// Resultado de CMSG_REALM_TICKET_REQUEST (R21). Viaja por nombre en el JSON del authserver HTTPS.
enum class TicketResult : std::uint8_t {
    TICKET_OK = 0,
    TICKET_UNKNOWN_REALM = 1,
    TICKET_REALM_OFFLINE = 2,
    TICKET_RATE_LIMITED = 3,
};

// Resultado de CMSG_AUTH_SESSION en el worldserver (R26-R27).
enum class AuthResult : std::uint8_t {
    AUTH_OK = 0,
    AUTH_INVALID_TICKET = 1,
    AUTH_BANNED = 2,
    AUTH_SUSPENDED = 3,
    AUTH_UNAVAILABLE = 4,
    AUTH_VERSION_INVALID = 5,
    AUTH_SERVER_FULL = 6,
};

// Motivo de SMSG_SESSION_CLOSED (R29 y 19-gm-y-moderacion.md).
enum class SessionCloseReason : std::uint8_t {
    DUPLICATE_LOGIN = 0,
    BANNED = 1,
    SUSPENDED = 2,
    KICKED = 3,
    SERVER_SHUTDOWN = 4,
    IDLE = 5,
    PROTOCOL_ERROR = 6,
};

// Resultado de crear un personaje o comprobar un nombre (02-personajes.md, R6-R17).
enum class CharCreateResult : std::uint8_t {
    CHAR_CREATE_SUCCESS = 0,
    CHAR_CREATE_DISABLED = 1,
    CHAR_CREATE_INVALID_RACE_CLASS = 2,
    CHAR_CREATE_INVALID_APPEARANCE = 3,
    CHAR_NAME_INVALID_LENGTH = 4,
    CHAR_NAME_INVALID_CHARACTERS = 5,
    CHAR_NAME_THREE_CONSECUTIVE = 6,
    CHAR_NAME_RESERVED = 7,
    CHAR_NAME_PROFANE = 8,
    CHAR_CREATE_NAME_IN_USE = 9,
    CHAR_CREATE_SERVER_LIMIT = 10,
    CHAR_CREATE_RATE_LIMITED = 11,
    CHAR_CREATE_ERROR = 12,
};

// Resultado de borrar un personaje (R18-R23).
enum class CharDeleteResult : std::uint8_t {
    CHAR_DELETE_SUCCESS = 0,
    CHAR_DELETE_FAILED = 1,
    CHAR_DELETE_FAILED_GUILD_LEADER = 2,
    CHAR_DELETE_FAILED_BATTLE = 3,
};

// Motivo de SMSG_CHARACTER_LOGIN_FAILED (R28-R30).
enum class CharLoginFailure : std::uint8_t {
    LOGIN_NO_CHARACTER = 0,
    LOGIN_CHARACTER_BANNED = 1,
    LOGIN_RENAME_REQUIRED = 2,
    LOGIN_TIMEOUT = 3,
    LOGIN_ERROR = 4,
};

// Resultado de CMSG_LOGOUT_REQUEST (R36-R38).
enum class LogoutResult : std::uint8_t {
    LOGOUT_OK = 0,
    LOGOUT_IN_COMBAT = 1,
    LOGOUT_BUSY = 2,
};

// Motivo de SMSG_LOGOUT_CANCEL_ACK (R39).
enum class LogoutCancelReason : std::uint8_t {
    REQUESTED = 0,
    COMBAT = 1,
};

// Tipo de objeto del mundo en SMSG_OBJECT_CREATE (propuesta para la spec 21, movimiento y visibilidad).
enum class ObjectType : std::uint8_t {
    OBJECT_PLAYER = 0,
    OBJECT_NPC = 1,
    OBJECT_CREATURE = 2,
    OBJECT_GAMEOBJECT = 3,
};

// Motivo de SMSG_SPELL_FAILED: validación de CMSG_CAST_SPELL (05, "Validación de un lanzamiento") o interrupción de un lanzamiento en curso.
enum class SpellFailReason : std::uint8_t {
    SPELL_FAILED_NOT_KNOWN = 0,
    SPELL_FAILED_GCD_ACTIVE = 1,
    SPELL_FAILED_ON_COOLDOWN = 2,
    SPELL_FAILED_NO_POWER = 3,
    SPELL_FAILED_OUT_OF_RANGE = 4,
    SPELL_FAILED_BAD_TARGET = 5,
    SPELL_FAILED_MOVING = 6,
    SPELL_FAILED_CONTROLLED = 7,
    SPELL_FAILED_SILENCED = 8,
    SPELL_FAILED_SCHOOL_LOCKED = 9,
    SPELL_FAILED_CASTER_DEAD = 10,
    SPELL_FAILED_TARGET_DEAD = 11,
    SPELL_FAILED_IN_COMBAT = 12,
    SPELL_FAILED_ALREADY_CASTING = 13,
    SPELL_FAILED_REQUIREMENTS = 14,
    SPELL_FAILED_NO_SECONDARY = 15,
    SPELL_FAILED_IMMUNE = 16,
    SPELL_FAILED_INTERRUPTED = 17,
    SPELL_FAILED_CANCELLED = 18,
    SPELL_FAILED_MOVED = 19,
    SPELL_FAILED_PASSIVE = 20,
    SPELL_FAILED_RATE_LIMITED = 21,
};

// Resultado de CMSG_LEARN_TALENT en SMSG_TALENTS (06, R7 y R8). TALENT_INFO = solo información (al entrar o al subir de nivel).
enum class TalentResult : std::uint8_t {
    TALENT_INFO = 0,
    TALENT_OK = 1,
    TALENT_ROW_LOCKED = 2,
    TALENT_INVALID = 3,
    TALENT_IN_COMBAT = 4,
    TALENT_NOT_RESTING = 5,
    TALENT_TOO_SOON = 6,
};

// Estado de cada hechizo en SMSG_TRAINER_LIST.
enum class TrainerSpellState : std::uint8_t {
    TRAINER_SPELL_AVAILABLE = 0,
    TRAINER_SPELL_LEVEL_TOO_LOW = 1,
    TRAINER_SPELL_KNOWN = 2,
};

// Resultado de CMSG_TRAINER_BUY_SPELL (06, R5).
enum class TrainerBuyResult : std::uint8_t {
    TRAINER_BUY_OK = 0,
    TRAINER_BUY_NOT_ENOUGH_MONEY = 1,
    TRAINER_BUY_LEVEL_TOO_LOW = 2,
    TRAINER_BUY_ALREADY_KNOWN = 3,
    TRAINER_BUY_NOT_AVAILABLE = 4,
};

enum class Opcode : std::uint16_t {
    CMSG_PING = 0x0001,  // worldserver · sequence:u32
    SMSG_PONG = 0x0002,  // worldserver · sequence:u32
    CMSG_AUTH_SESSION = 0x0010,  // worldserver · ticket:bytes, client_version:u32
    SMSG_AUTH_RESPONSE = 0x0011,  // worldserver · result:AuthResult, access_level:u8, reconnect_ticket:bytes
    SMSG_SESSION_CLOSED = 0x0012,  // worldserver · reason:SessionCloseReason
    CMSG_CHAR_ENUM = 0x0020,  // worldserver · sin campos
    SMSG_CHAR_ENUM = 0x0021,  // worldserver · characters:[guid:u64, name:string, race_id:u8, class_id:u8, level:u8, zone_id:u16, body_type:u8, skin_tone:u8, head:u8, hair_style:u8, hair_color:u8, beard:u8, at_login:u32, banned:u8, purge_at:u64], last_guid:u64
    CMSG_CHAR_NAME_CHECK = 0x0022,  // worldserver · name:string
    SMSG_CHAR_NAME_CHECK = 0x0023,  // worldserver · result:CharCreateResult
    CMSG_CHAR_CREATE = 0x0024,  // worldserver · name:string, race_id:u8, class_id:u8, body_type:u8, skin_tone:u8, head:u8, hair_style:u8, hair_color:u8, beard:u8
    SMSG_CHAR_CREATE = 0x0025,  // worldserver · result:CharCreateResult, guid:u64
    CMSG_CHAR_DELETE = 0x0026,  // worldserver · guid:u64, confirmation:string
    SMSG_CHAR_DELETE = 0x0027,  // worldserver · result:CharDeleteResult, purge_at:u64
    CMSG_PLAYER_LOGIN = 0x0030,  // worldserver · guid:u64
    SMSG_LOGIN_VERIFY_WORLD = 0x0031,  // worldserver · map_id:u16, x:f32, y:f32, facing:u8
    SMSG_CHARACTER_LOGIN_FAILED = 0x0032,  // worldserver · reason:CharLoginFailure
    SMSG_FIRST_LOGIN_INTRO = 0x0033,  // worldserver · race_id:u8, intro_text_id:u32
    CMSG_LOGOUT_REQUEST = 0x0040,  // worldserver · sin campos
    SMSG_LOGOUT_COMPLETE = 0x0041,  // worldserver · sin campos
    SMSG_LOGOUT_RESPONSE = 0x0042,  // worldserver · result:LogoutResult, instant:u8, wait_seconds:u8
    CMSG_LOGOUT_CANCEL = 0x0043,  // worldserver · sin campos
    SMSG_LOGOUT_CANCEL_ACK = 0x0044,  // worldserver · reason:LogoutCancelReason
    SMSG_CHUNK_AVAILABLE = 0x0050,  // worldserver · map_id:u16, chunks:[cx:i32, cy:i32, version:u32]
    CMSG_CHUNK_REQUEST = 0x0051,  // worldserver · map_id:u16, chunks:[cx:i32, cy:i32]
    SMSG_CHUNK_DATA = 0x0052,  // worldserver · map_id:u16, cx:i32, cy:i32, version:u32, decal_seed:u32, corners:bytes, objects:[kind:u16, x:f32, y:f32]
    SMSG_OBJECT_CREATE = 0x0060,  // worldserver · guid:u64, type:ObjectType, template_id:u32, name:string, level:u8, faction:u8, race_id:u8, class_id:u8, body_type:u8, skin_tone:u8, head:u8, hair_style:u8, hair_color:u8, beard:u8, x:f32, y:f32, facing:u8, speed:f32
    SMSG_OBJECT_DESTROY = 0x0061,  // worldserver · guid:u64
    SMSG_MOVE_UPDATE = 0x0062,  // worldserver · guid:u64, x:f32, y:f32, facing:u8, moving:u8, server_tick:u32
    CMSG_MOVE_INPUT = 0x0070,  // worldserver · sequence:u32, direction:u8
    SMSG_MOVE_ACK = 0x0071,  // worldserver · sequence:u32, x:f32, y:f32, speed:f32
    CMSG_CAST_SPELL = 0x0600,  // worldserver · cast_id:u32, spell_id:u32, target_guid:u64, target_x:f32, target_y:f32
    SMSG_SPELL_START = 0x0601,  // worldserver · caster_guid:u64, cast_id:u32, spell_id:u32, target_guid:u64, cast_time_ms:u32
    SMSG_SPELL_GO = 0x0602,  // worldserver · caster_guid:u64, cast_id:u32, spell_id:u32, targets:[guid:u64]
    SMSG_SPELL_FAILED = 0x0603,  // worldserver · caster_guid:u64, cast_id:u32, spell_id:u32, reason:SpellFailReason
    CMSG_CANCEL_CAST = 0x0604,  // worldserver · spell_id:u32
    SMSG_AURA_UPDATE = 0x0605,  // worldserver · unit_guid:u64, slot:u8, spell_id:u32, caster_guid:u64, stacks:u8, duration_ms:u32, remaining_ms:u32, flags:u8
    SMSG_SPELLBOOK = 0x0606,  // worldserver · spells:[spell_id:u32], cooldowns:[spell_id:u32, remaining_ms:u32], secondary_power:u8
    CMSG_LEARN_TALENT = 0x0607,  // worldserver · row:u8, column:u8
    SMSG_TALENTS = 0x0608,  // worldserver · result:TalentResult, unlocked_rows:u8, choices:[row:u8, column:u8, spell_id:u32], next_change_ms:u32
    SMSG_COOLDOWN = 0x0609,  // worldserver · spell_id:u32, duration_ms:u32, category_id:u32, gcd_ms:u32
    CMSG_CANCEL_AURA = 0x060A,  // worldserver · spell_id:u32
    CMSG_TRAINER_LIST = 0x060B,  // worldserver · npc_guid:u64
    SMSG_TRAINER_LIST = 0x060C,  // worldserver · npc_guid:u64, spells:[spell_id:u32, cost_copper:u32, required_level:u8, state:TrainerSpellState]
    CMSG_TRAINER_BUY_SPELL = 0x060D,  // worldserver · npc_guid:u64, spell_id:u32
    SMSG_TRAINER_BUY_RESULT = 0x060E,  // worldserver · spell_id:u32, result:TrainerBuyResult
};

// Minimum session state, as declared in opcodes.json:
// 0 = unauthenticated, 1 = authenticated, 2 = in_world.
inline constexpr std::uint8_t opcode_min_state(Opcode opcode) {
    switch (opcode) {
        case Opcode::CMSG_PING: return 0;
        case Opcode::SMSG_PONG: return 0;
        case Opcode::CMSG_AUTH_SESSION: return 0;
        case Opcode::SMSG_AUTH_RESPONSE: return 0;
        case Opcode::SMSG_SESSION_CLOSED: return 0;
        case Opcode::CMSG_CHAR_ENUM: return 1;
        case Opcode::SMSG_CHAR_ENUM: return 1;
        case Opcode::CMSG_CHAR_NAME_CHECK: return 1;
        case Opcode::SMSG_CHAR_NAME_CHECK: return 1;
        case Opcode::CMSG_CHAR_CREATE: return 1;
        case Opcode::SMSG_CHAR_CREATE: return 1;
        case Opcode::CMSG_CHAR_DELETE: return 1;
        case Opcode::SMSG_CHAR_DELETE: return 1;
        case Opcode::CMSG_PLAYER_LOGIN: return 1;
        case Opcode::SMSG_LOGIN_VERIFY_WORLD: return 1;
        case Opcode::SMSG_CHARACTER_LOGIN_FAILED: return 1;
        case Opcode::SMSG_FIRST_LOGIN_INTRO: return 2;
        case Opcode::CMSG_LOGOUT_REQUEST: return 2;
        case Opcode::SMSG_LOGOUT_COMPLETE: return 2;
        case Opcode::SMSG_LOGOUT_RESPONSE: return 2;
        case Opcode::CMSG_LOGOUT_CANCEL: return 2;
        case Opcode::SMSG_LOGOUT_CANCEL_ACK: return 2;
        case Opcode::SMSG_CHUNK_AVAILABLE: return 2;
        case Opcode::CMSG_CHUNK_REQUEST: return 2;
        case Opcode::SMSG_CHUNK_DATA: return 2;
        case Opcode::SMSG_OBJECT_CREATE: return 2;
        case Opcode::SMSG_OBJECT_DESTROY: return 2;
        case Opcode::SMSG_MOVE_UPDATE: return 2;
        case Opcode::CMSG_MOVE_INPUT: return 2;
        case Opcode::SMSG_MOVE_ACK: return 2;
        case Opcode::CMSG_CAST_SPELL: return 2;
        case Opcode::SMSG_SPELL_START: return 2;
        case Opcode::SMSG_SPELL_GO: return 2;
        case Opcode::SMSG_SPELL_FAILED: return 2;
        case Opcode::CMSG_CANCEL_CAST: return 2;
        case Opcode::SMSG_AURA_UPDATE: return 2;
        case Opcode::SMSG_SPELLBOOK: return 2;
        case Opcode::CMSG_LEARN_TALENT: return 2;
        case Opcode::SMSG_TALENTS: return 2;
        case Opcode::SMSG_COOLDOWN: return 2;
        case Opcode::CMSG_CANCEL_AURA: return 2;
        case Opcode::CMSG_TRAINER_LIST: return 2;
        case Opcode::SMSG_TRAINER_LIST: return 2;
        case Opcode::CMSG_TRAINER_BUY_SPELL: return 2;
        case Opcode::SMSG_TRAINER_BUY_RESULT: return 2;
    }
    return 0xFF;
}

inline constexpr const char* opcode_name(Opcode opcode) {
    switch (opcode) {
        case Opcode::CMSG_PING: return "CMSG_PING";
        case Opcode::SMSG_PONG: return "SMSG_PONG";
        case Opcode::CMSG_AUTH_SESSION: return "CMSG_AUTH_SESSION";
        case Opcode::SMSG_AUTH_RESPONSE: return "SMSG_AUTH_RESPONSE";
        case Opcode::SMSG_SESSION_CLOSED: return "SMSG_SESSION_CLOSED";
        case Opcode::CMSG_CHAR_ENUM: return "CMSG_CHAR_ENUM";
        case Opcode::SMSG_CHAR_ENUM: return "SMSG_CHAR_ENUM";
        case Opcode::CMSG_CHAR_NAME_CHECK: return "CMSG_CHAR_NAME_CHECK";
        case Opcode::SMSG_CHAR_NAME_CHECK: return "SMSG_CHAR_NAME_CHECK";
        case Opcode::CMSG_CHAR_CREATE: return "CMSG_CHAR_CREATE";
        case Opcode::SMSG_CHAR_CREATE: return "SMSG_CHAR_CREATE";
        case Opcode::CMSG_CHAR_DELETE: return "CMSG_CHAR_DELETE";
        case Opcode::SMSG_CHAR_DELETE: return "SMSG_CHAR_DELETE";
        case Opcode::CMSG_PLAYER_LOGIN: return "CMSG_PLAYER_LOGIN";
        case Opcode::SMSG_LOGIN_VERIFY_WORLD: return "SMSG_LOGIN_VERIFY_WORLD";
        case Opcode::SMSG_CHARACTER_LOGIN_FAILED: return "SMSG_CHARACTER_LOGIN_FAILED";
        case Opcode::SMSG_FIRST_LOGIN_INTRO: return "SMSG_FIRST_LOGIN_INTRO";
        case Opcode::CMSG_LOGOUT_REQUEST: return "CMSG_LOGOUT_REQUEST";
        case Opcode::SMSG_LOGOUT_COMPLETE: return "SMSG_LOGOUT_COMPLETE";
        case Opcode::SMSG_LOGOUT_RESPONSE: return "SMSG_LOGOUT_RESPONSE";
        case Opcode::CMSG_LOGOUT_CANCEL: return "CMSG_LOGOUT_CANCEL";
        case Opcode::SMSG_LOGOUT_CANCEL_ACK: return "SMSG_LOGOUT_CANCEL_ACK";
        case Opcode::SMSG_CHUNK_AVAILABLE: return "SMSG_CHUNK_AVAILABLE";
        case Opcode::CMSG_CHUNK_REQUEST: return "CMSG_CHUNK_REQUEST";
        case Opcode::SMSG_CHUNK_DATA: return "SMSG_CHUNK_DATA";
        case Opcode::SMSG_OBJECT_CREATE: return "SMSG_OBJECT_CREATE";
        case Opcode::SMSG_OBJECT_DESTROY: return "SMSG_OBJECT_DESTROY";
        case Opcode::SMSG_MOVE_UPDATE: return "SMSG_MOVE_UPDATE";
        case Opcode::CMSG_MOVE_INPUT: return "CMSG_MOVE_INPUT";
        case Opcode::SMSG_MOVE_ACK: return "SMSG_MOVE_ACK";
        case Opcode::CMSG_CAST_SPELL: return "CMSG_CAST_SPELL";
        case Opcode::SMSG_SPELL_START: return "SMSG_SPELL_START";
        case Opcode::SMSG_SPELL_GO: return "SMSG_SPELL_GO";
        case Opcode::SMSG_SPELL_FAILED: return "SMSG_SPELL_FAILED";
        case Opcode::CMSG_CANCEL_CAST: return "CMSG_CANCEL_CAST";
        case Opcode::SMSG_AURA_UPDATE: return "SMSG_AURA_UPDATE";
        case Opcode::SMSG_SPELLBOOK: return "SMSG_SPELLBOOK";
        case Opcode::CMSG_LEARN_TALENT: return "CMSG_LEARN_TALENT";
        case Opcode::SMSG_TALENTS: return "SMSG_TALENTS";
        case Opcode::SMSG_COOLDOWN: return "SMSG_COOLDOWN";
        case Opcode::CMSG_CANCEL_AURA: return "CMSG_CANCEL_AURA";
        case Opcode::CMSG_TRAINER_LIST: return "CMSG_TRAINER_LIST";
        case Opcode::SMSG_TRAINER_LIST: return "SMSG_TRAINER_LIST";
        case Opcode::CMSG_TRAINER_BUY_SPELL: return "CMSG_TRAINER_BUY_SPELL";
        case Opcode::SMSG_TRAINER_BUY_RESULT: return "SMSG_TRAINER_BUY_RESULT";
    }
    return "UNKNOWN";
}

}  // namespace tf
