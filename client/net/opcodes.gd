# GENERADO por tools/protocol/gen.py a partir de shared/protocol/opcodes.json. No lo edites a mano.
class_name Opcodes
extends RefCounted

const PROTOCOL_VERSION := 1

## Session states, lowest to highest (as declared in opcodes.json).
const STATE_UNAUTHENTICATED := 0
const STATE_AUTHENTICATED := 1
const STATE_IN_WORLD := 2

## Resultado de CMSG_AUTH_LOGON (docs/sistemas/01-cuentas-y-acceso.md, R11-R18). Viaja por nombre en el JSON del authserver HTTPS.
enum LogonResult { LOGON_OK = 0, LOGON_INVALID_CREDENTIALS = 1, LOGON_BANNED = 2, LOGON_SUSPENDED = 3, LOGON_RATE_LIMITED = 4, LOGON_VERSION_INVALID = 5, LOGON_SERVER_BUSY = 6 }

## Estado de un reino en la lista (01-cuentas-y-acceso.md, R20). Viaja por nombre en el JSON del authserver HTTPS.
enum RealmStatus { REALM_ONLINE = 0, REALM_OFFLINE = 1, REALM_FULL = 2, REALM_RECOMMENDED = 3 }

## Población aproximada de un reino (R20). Viaja por nombre en el JSON del authserver HTTPS.
enum RealmPopulation { POPULATION_LOW = 0, POPULATION_MEDIUM = 1, POPULATION_HIGH = 2, POPULATION_FULL = 3 }

## Resultado de CMSG_REALM_TICKET_REQUEST (R21). Viaja por nombre en el JSON del authserver HTTPS.
enum TicketResult { TICKET_OK = 0, TICKET_UNKNOWN_REALM = 1, TICKET_REALM_OFFLINE = 2, TICKET_RATE_LIMITED = 3 }

## Resultado de CMSG_AUTH_SESSION en el worldserver (R26-R27).
enum AuthResult { AUTH_OK = 0, AUTH_INVALID_TICKET = 1, AUTH_BANNED = 2, AUTH_SUSPENDED = 3, AUTH_UNAVAILABLE = 4, AUTH_VERSION_INVALID = 5, AUTH_SERVER_FULL = 6 }

## Motivo de SMSG_SESSION_CLOSED (R29 y 19-gm-y-moderacion.md).
enum SessionCloseReason { DUPLICATE_LOGIN = 0, BANNED = 1, SUSPENDED = 2, KICKED = 3, SERVER_SHUTDOWN = 4, IDLE = 5, PROTOCOL_ERROR = 6 }

## Resultado de crear un personaje o comprobar un nombre (02-personajes.md, R6-R17).
enum CharCreateResult { CHAR_CREATE_SUCCESS = 0, CHAR_CREATE_DISABLED = 1, CHAR_CREATE_INVALID_RACE_CLASS = 2, CHAR_CREATE_INVALID_APPEARANCE = 3, CHAR_NAME_INVALID_LENGTH = 4, CHAR_NAME_INVALID_CHARACTERS = 5, CHAR_NAME_THREE_CONSECUTIVE = 6, CHAR_NAME_RESERVED = 7, CHAR_NAME_PROFANE = 8, CHAR_CREATE_NAME_IN_USE = 9, CHAR_CREATE_SERVER_LIMIT = 10, CHAR_CREATE_RATE_LIMITED = 11, CHAR_CREATE_ERROR = 12 }

## Resultado de borrar un personaje (R18-R23).
enum CharDeleteResult { CHAR_DELETE_SUCCESS = 0, CHAR_DELETE_FAILED = 1, CHAR_DELETE_FAILED_GUILD_LEADER = 2, CHAR_DELETE_FAILED_BATTLE = 3 }

## Motivo de SMSG_CHARACTER_LOGIN_FAILED (R28-R30).
enum CharLoginFailure { LOGIN_NO_CHARACTER = 0, LOGIN_CHARACTER_BANNED = 1, LOGIN_RENAME_REQUIRED = 2, LOGIN_TIMEOUT = 3, LOGIN_ERROR = 4 }

## Resultado de CMSG_LOGOUT_REQUEST (R36-R38).
enum LogoutResult { LOGOUT_OK = 0, LOGOUT_IN_COMBAT = 1, LOGOUT_BUSY = 2 }

## Motivo de SMSG_LOGOUT_CANCEL_ACK (R39).
enum LogoutCancelReason { REQUESTED = 0, COMBAT = 1 }

## Tipo de objeto del mundo en SMSG_OBJECT_CREATE (propuesta para la spec 21, movimiento y visibilidad).
enum ObjectType { OBJECT_PLAYER = 0, OBJECT_NPC = 1, OBJECT_CREATURE = 2, OBJECT_GAMEOBJECT = 3 }

## Motivo de SMSG_SPELL_FAILED: validación de CMSG_CAST_SPELL (05, "Validación de un lanzamiento") o interrupción de un lanzamiento en curso.
enum SpellFailReason { SPELL_FAILED_NOT_KNOWN = 0, SPELL_FAILED_GCD_ACTIVE = 1, SPELL_FAILED_ON_COOLDOWN = 2, SPELL_FAILED_NO_POWER = 3, SPELL_FAILED_OUT_OF_RANGE = 4, SPELL_FAILED_BAD_TARGET = 5, SPELL_FAILED_MOVING = 6, SPELL_FAILED_CONTROLLED = 7, SPELL_FAILED_SILENCED = 8, SPELL_FAILED_SCHOOL_LOCKED = 9, SPELL_FAILED_CASTER_DEAD = 10, SPELL_FAILED_TARGET_DEAD = 11, SPELL_FAILED_IN_COMBAT = 12, SPELL_FAILED_ALREADY_CASTING = 13, SPELL_FAILED_REQUIREMENTS = 14, SPELL_FAILED_NO_SECONDARY = 15, SPELL_FAILED_IMMUNE = 16, SPELL_FAILED_INTERRUPTED = 17, SPELL_FAILED_CANCELLED = 18, SPELL_FAILED_MOVED = 19, SPELL_FAILED_PASSIVE = 20, SPELL_FAILED_RATE_LIMITED = 21 }

## Resultado de CMSG_LEARN_TALENT en SMSG_TALENTS (06, R7 y R8). TALENT_INFO = solo información (al entrar o al subir de nivel).
enum TalentResult { TALENT_INFO = 0, TALENT_OK = 1, TALENT_ROW_LOCKED = 2, TALENT_INVALID = 3, TALENT_IN_COMBAT = 4, TALENT_NOT_RESTING = 5, TALENT_TOO_SOON = 6 }

## Estado de cada hechizo en SMSG_TRAINER_LIST.
enum TrainerSpellState { TRAINER_SPELL_AVAILABLE = 0, TRAINER_SPELL_LEVEL_TOO_LOW = 1, TRAINER_SPELL_KNOWN = 2 }

## Resultado de CMSG_TRAINER_BUY_SPELL (06, R5).
enum TrainerBuyResult { TRAINER_BUY_OK = 0, TRAINER_BUY_NOT_ENOUGH_MONEY = 1, TRAINER_BUY_LEVEL_TOO_LOW = 2, TRAINER_BUY_ALREADY_KNOWN = 3, TRAINER_BUY_NOT_AVAILABLE = 4 }

const CMSG_PING := 0x0001  # worldserver
const SMSG_PONG := 0x0002  # worldserver
const CMSG_AUTH_SESSION := 0x0010  # worldserver
const SMSG_AUTH_RESPONSE := 0x0011  # worldserver
const SMSG_SESSION_CLOSED := 0x0012  # worldserver
const CMSG_CHAR_ENUM := 0x0020  # worldserver
const SMSG_CHAR_ENUM := 0x0021  # worldserver
const CMSG_CHAR_NAME_CHECK := 0x0022  # worldserver
const SMSG_CHAR_NAME_CHECK := 0x0023  # worldserver
const CMSG_CHAR_CREATE := 0x0024  # worldserver
const SMSG_CHAR_CREATE := 0x0025  # worldserver
const CMSG_CHAR_DELETE := 0x0026  # worldserver
const SMSG_CHAR_DELETE := 0x0027  # worldserver
const CMSG_PLAYER_LOGIN := 0x0030  # worldserver
const SMSG_LOGIN_VERIFY_WORLD := 0x0031  # worldserver
const SMSG_CHARACTER_LOGIN_FAILED := 0x0032  # worldserver
const SMSG_FIRST_LOGIN_INTRO := 0x0033  # worldserver
const CMSG_LOGOUT_REQUEST := 0x0040  # worldserver
const SMSG_LOGOUT_COMPLETE := 0x0041  # worldserver
const SMSG_LOGOUT_RESPONSE := 0x0042  # worldserver
const CMSG_LOGOUT_CANCEL := 0x0043  # worldserver
const SMSG_LOGOUT_CANCEL_ACK := 0x0044  # worldserver
const SMSG_CHUNK_AVAILABLE := 0x0050  # worldserver
const CMSG_CHUNK_REQUEST := 0x0051  # worldserver
const SMSG_CHUNK_DATA := 0x0052  # worldserver
const SMSG_OBJECT_CREATE := 0x0060  # worldserver
const SMSG_OBJECT_DESTROY := 0x0061  # worldserver
const SMSG_MOVE_UPDATE := 0x0062  # worldserver
const CMSG_MOVE_INPUT := 0x0070  # worldserver
const SMSG_MOVE_ACK := 0x0071  # worldserver
const CMSG_CAST_SPELL := 0x0600  # worldserver
const SMSG_SPELL_START := 0x0601  # worldserver
const SMSG_SPELL_GO := 0x0602  # worldserver
const SMSG_SPELL_FAILED := 0x0603  # worldserver
const CMSG_CANCEL_CAST := 0x0604  # worldserver
const SMSG_AURA_UPDATE := 0x0605  # worldserver
const SMSG_SPELLBOOK := 0x0606  # worldserver
const CMSG_LEARN_TALENT := 0x0607  # worldserver
const SMSG_TALENTS := 0x0608  # worldserver
const SMSG_COOLDOWN := 0x0609  # worldserver
const CMSG_CANCEL_AURA := 0x060A  # worldserver
const CMSG_TRAINER_LIST := 0x060B  # worldserver
const SMSG_TRAINER_LIST := 0x060C  # worldserver
const CMSG_TRAINER_BUY_SPELL := 0x060D  # worldserver
const SMSG_TRAINER_BUY_RESULT := 0x060E  # worldserver

## Opcode -> name.
const NAMES := {
	CMSG_PING: "CMSG_PING",
	SMSG_PONG: "SMSG_PONG",
	CMSG_AUTH_SESSION: "CMSG_AUTH_SESSION",
	SMSG_AUTH_RESPONSE: "SMSG_AUTH_RESPONSE",
	SMSG_SESSION_CLOSED: "SMSG_SESSION_CLOSED",
	CMSG_CHAR_ENUM: "CMSG_CHAR_ENUM",
	SMSG_CHAR_ENUM: "SMSG_CHAR_ENUM",
	CMSG_CHAR_NAME_CHECK: "CMSG_CHAR_NAME_CHECK",
	SMSG_CHAR_NAME_CHECK: "SMSG_CHAR_NAME_CHECK",
	CMSG_CHAR_CREATE: "CMSG_CHAR_CREATE",
	SMSG_CHAR_CREATE: "SMSG_CHAR_CREATE",
	CMSG_CHAR_DELETE: "CMSG_CHAR_DELETE",
	SMSG_CHAR_DELETE: "SMSG_CHAR_DELETE",
	CMSG_PLAYER_LOGIN: "CMSG_PLAYER_LOGIN",
	SMSG_LOGIN_VERIFY_WORLD: "SMSG_LOGIN_VERIFY_WORLD",
	SMSG_CHARACTER_LOGIN_FAILED: "SMSG_CHARACTER_LOGIN_FAILED",
	SMSG_FIRST_LOGIN_INTRO: "SMSG_FIRST_LOGIN_INTRO",
	CMSG_LOGOUT_REQUEST: "CMSG_LOGOUT_REQUEST",
	SMSG_LOGOUT_COMPLETE: "SMSG_LOGOUT_COMPLETE",
	SMSG_LOGOUT_RESPONSE: "SMSG_LOGOUT_RESPONSE",
	CMSG_LOGOUT_CANCEL: "CMSG_LOGOUT_CANCEL",
	SMSG_LOGOUT_CANCEL_ACK: "SMSG_LOGOUT_CANCEL_ACK",
	SMSG_CHUNK_AVAILABLE: "SMSG_CHUNK_AVAILABLE",
	CMSG_CHUNK_REQUEST: "CMSG_CHUNK_REQUEST",
	SMSG_CHUNK_DATA: "SMSG_CHUNK_DATA",
	SMSG_OBJECT_CREATE: "SMSG_OBJECT_CREATE",
	SMSG_OBJECT_DESTROY: "SMSG_OBJECT_DESTROY",
	SMSG_MOVE_UPDATE: "SMSG_MOVE_UPDATE",
	CMSG_MOVE_INPUT: "CMSG_MOVE_INPUT",
	SMSG_MOVE_ACK: "SMSG_MOVE_ACK",
	CMSG_CAST_SPELL: "CMSG_CAST_SPELL",
	SMSG_SPELL_START: "SMSG_SPELL_START",
	SMSG_SPELL_GO: "SMSG_SPELL_GO",
	SMSG_SPELL_FAILED: "SMSG_SPELL_FAILED",
	CMSG_CANCEL_CAST: "CMSG_CANCEL_CAST",
	SMSG_AURA_UPDATE: "SMSG_AURA_UPDATE",
	SMSG_SPELLBOOK: "SMSG_SPELLBOOK",
	CMSG_LEARN_TALENT: "CMSG_LEARN_TALENT",
	SMSG_TALENTS: "SMSG_TALENTS",
	SMSG_COOLDOWN: "SMSG_COOLDOWN",
	CMSG_CANCEL_AURA: "CMSG_CANCEL_AURA",
	CMSG_TRAINER_LIST: "CMSG_TRAINER_LIST",
	SMSG_TRAINER_LIST: "SMSG_TRAINER_LIST",
	CMSG_TRAINER_BUY_SPELL: "CMSG_TRAINER_BUY_SPELL",
	SMSG_TRAINER_BUY_RESULT: "SMSG_TRAINER_BUY_RESULT",
}

## Opcode -> minimum session state in which it is accepted.
const MIN_STATE := {
	CMSG_PING: STATE_UNAUTHENTICATED,
	SMSG_PONG: STATE_UNAUTHENTICATED,
	CMSG_AUTH_SESSION: STATE_UNAUTHENTICATED,
	SMSG_AUTH_RESPONSE: STATE_UNAUTHENTICATED,
	SMSG_SESSION_CLOSED: STATE_UNAUTHENTICATED,
	CMSG_CHAR_ENUM: STATE_AUTHENTICATED,
	SMSG_CHAR_ENUM: STATE_AUTHENTICATED,
	CMSG_CHAR_NAME_CHECK: STATE_AUTHENTICATED,
	SMSG_CHAR_NAME_CHECK: STATE_AUTHENTICATED,
	CMSG_CHAR_CREATE: STATE_AUTHENTICATED,
	SMSG_CHAR_CREATE: STATE_AUTHENTICATED,
	CMSG_CHAR_DELETE: STATE_AUTHENTICATED,
	SMSG_CHAR_DELETE: STATE_AUTHENTICATED,
	CMSG_PLAYER_LOGIN: STATE_AUTHENTICATED,
	SMSG_LOGIN_VERIFY_WORLD: STATE_AUTHENTICATED,
	SMSG_CHARACTER_LOGIN_FAILED: STATE_AUTHENTICATED,
	SMSG_FIRST_LOGIN_INTRO: STATE_IN_WORLD,
	CMSG_LOGOUT_REQUEST: STATE_IN_WORLD,
	SMSG_LOGOUT_COMPLETE: STATE_IN_WORLD,
	SMSG_LOGOUT_RESPONSE: STATE_IN_WORLD,
	CMSG_LOGOUT_CANCEL: STATE_IN_WORLD,
	SMSG_LOGOUT_CANCEL_ACK: STATE_IN_WORLD,
	SMSG_CHUNK_AVAILABLE: STATE_IN_WORLD,
	CMSG_CHUNK_REQUEST: STATE_IN_WORLD,
	SMSG_CHUNK_DATA: STATE_IN_WORLD,
	SMSG_OBJECT_CREATE: STATE_IN_WORLD,
	SMSG_OBJECT_DESTROY: STATE_IN_WORLD,
	SMSG_MOVE_UPDATE: STATE_IN_WORLD,
	CMSG_MOVE_INPUT: STATE_IN_WORLD,
	SMSG_MOVE_ACK: STATE_IN_WORLD,
	CMSG_CAST_SPELL: STATE_IN_WORLD,
	SMSG_SPELL_START: STATE_IN_WORLD,
	SMSG_SPELL_GO: STATE_IN_WORLD,
	SMSG_SPELL_FAILED: STATE_IN_WORLD,
	CMSG_CANCEL_CAST: STATE_IN_WORLD,
	SMSG_AURA_UPDATE: STATE_IN_WORLD,
	SMSG_SPELLBOOK: STATE_IN_WORLD,
	CMSG_LEARN_TALENT: STATE_IN_WORLD,
	SMSG_TALENTS: STATE_IN_WORLD,
	SMSG_COOLDOWN: STATE_IN_WORLD,
	CMSG_CANCEL_AURA: STATE_IN_WORLD,
	CMSG_TRAINER_LIST: STATE_IN_WORLD,
	SMSG_TRAINER_LIST: STATE_IN_WORLD,
	CMSG_TRAINER_BUY_SPELL: STATE_IN_WORLD,
	SMSG_TRAINER_BUY_RESULT: STATE_IN_WORLD,
}

## Opcode -> service that handles it.
const SERVICE := {
	CMSG_PING: "worldserver",
	SMSG_PONG: "worldserver",
	CMSG_AUTH_SESSION: "worldserver",
	SMSG_AUTH_RESPONSE: "worldserver",
	SMSG_SESSION_CLOSED: "worldserver",
	CMSG_CHAR_ENUM: "worldserver",
	SMSG_CHAR_ENUM: "worldserver",
	CMSG_CHAR_NAME_CHECK: "worldserver",
	SMSG_CHAR_NAME_CHECK: "worldserver",
	CMSG_CHAR_CREATE: "worldserver",
	SMSG_CHAR_CREATE: "worldserver",
	CMSG_CHAR_DELETE: "worldserver",
	SMSG_CHAR_DELETE: "worldserver",
	CMSG_PLAYER_LOGIN: "worldserver",
	SMSG_LOGIN_VERIFY_WORLD: "worldserver",
	SMSG_CHARACTER_LOGIN_FAILED: "worldserver",
	SMSG_FIRST_LOGIN_INTRO: "worldserver",
	CMSG_LOGOUT_REQUEST: "worldserver",
	SMSG_LOGOUT_COMPLETE: "worldserver",
	SMSG_LOGOUT_RESPONSE: "worldserver",
	CMSG_LOGOUT_CANCEL: "worldserver",
	SMSG_LOGOUT_CANCEL_ACK: "worldserver",
	SMSG_CHUNK_AVAILABLE: "worldserver",
	CMSG_CHUNK_REQUEST: "worldserver",
	SMSG_CHUNK_DATA: "worldserver",
	SMSG_OBJECT_CREATE: "worldserver",
	SMSG_OBJECT_DESTROY: "worldserver",
	SMSG_MOVE_UPDATE: "worldserver",
	CMSG_MOVE_INPUT: "worldserver",
	SMSG_MOVE_ACK: "worldserver",
	CMSG_CAST_SPELL: "worldserver",
	SMSG_SPELL_START: "worldserver",
	SMSG_SPELL_GO: "worldserver",
	SMSG_SPELL_FAILED: "worldserver",
	CMSG_CANCEL_CAST: "worldserver",
	SMSG_AURA_UPDATE: "worldserver",
	SMSG_SPELLBOOK: "worldserver",
	CMSG_LEARN_TALENT: "worldserver",
	SMSG_TALENTS: "worldserver",
	SMSG_COOLDOWN: "worldserver",
	CMSG_CANCEL_AURA: "worldserver",
	CMSG_TRAINER_LIST: "worldserver",
	SMSG_TRAINER_LIST: "worldserver",
	CMSG_TRAINER_BUY_SPELL: "worldserver",
	SMSG_TRAINER_BUY_RESULT: "worldserver",
}

## Opcode -> fields in wire order: [name, type] or [name, "array", [element fields]].
const FIELDS := {
	CMSG_PING: [["sequence", "u32"]],
	SMSG_PONG: [["sequence", "u32"]],
	CMSG_AUTH_SESSION: [["ticket", "bytes"], ["client_version", "u32"]],
	SMSG_AUTH_RESPONSE: [["result", "u8"], ["access_level", "u8"], ["reconnect_ticket", "bytes"]],
	SMSG_SESSION_CLOSED: [["reason", "u8"]],
	CMSG_CHAR_ENUM: [],
	SMSG_CHAR_ENUM: [["characters", "array", [["guid", "u64"], ["name", "string"], ["race_id", "u8"], ["class_id", "u8"], ["level", "u8"], ["zone_id", "u16"], ["body_type", "u8"], ["skin_tone", "u8"], ["head", "u8"], ["hair_style", "u8"], ["hair_color", "u8"], ["beard", "u8"], ["at_login", "u32"], ["banned", "u8"], ["purge_at", "u64"]]], ["last_guid", "u64"]],
	CMSG_CHAR_NAME_CHECK: [["name", "string"]],
	SMSG_CHAR_NAME_CHECK: [["result", "u8"]],
	CMSG_CHAR_CREATE: [["name", "string"], ["race_id", "u8"], ["class_id", "u8"], ["body_type", "u8"], ["skin_tone", "u8"], ["head", "u8"], ["hair_style", "u8"], ["hair_color", "u8"], ["beard", "u8"]],
	SMSG_CHAR_CREATE: [["result", "u8"], ["guid", "u64"]],
	CMSG_CHAR_DELETE: [["guid", "u64"], ["confirmation", "string"]],
	SMSG_CHAR_DELETE: [["result", "u8"], ["purge_at", "u64"]],
	CMSG_PLAYER_LOGIN: [["guid", "u64"]],
	SMSG_LOGIN_VERIFY_WORLD: [["map_id", "u16"], ["x", "f32"], ["y", "f32"], ["facing", "u8"]],
	SMSG_CHARACTER_LOGIN_FAILED: [["reason", "u8"]],
	SMSG_FIRST_LOGIN_INTRO: [["race_id", "u8"], ["intro_text_id", "u32"]],
	CMSG_LOGOUT_REQUEST: [],
	SMSG_LOGOUT_COMPLETE: [],
	SMSG_LOGOUT_RESPONSE: [["result", "u8"], ["instant", "u8"], ["wait_seconds", "u8"]],
	CMSG_LOGOUT_CANCEL: [],
	SMSG_LOGOUT_CANCEL_ACK: [["reason", "u8"]],
	SMSG_CHUNK_AVAILABLE: [["map_id", "u16"], ["chunks", "array", [["cx", "i32"], ["cy", "i32"], ["version", "u32"]]]],
	CMSG_CHUNK_REQUEST: [["map_id", "u16"], ["chunks", "array", [["cx", "i32"], ["cy", "i32"]]]],
	SMSG_CHUNK_DATA: [["map_id", "u16"], ["cx", "i32"], ["cy", "i32"], ["version", "u32"], ["decal_seed", "u32"], ["corners", "bytes"], ["objects", "array", [["kind", "u16"], ["x", "f32"], ["y", "f32"]]]],
	SMSG_OBJECT_CREATE: [["guid", "u64"], ["type", "u8"], ["template_id", "u32"], ["name", "string"], ["level", "u8"], ["faction", "u8"], ["race_id", "u8"], ["class_id", "u8"], ["body_type", "u8"], ["skin_tone", "u8"], ["head", "u8"], ["hair_style", "u8"], ["hair_color", "u8"], ["beard", "u8"], ["x", "f32"], ["y", "f32"], ["facing", "u8"], ["speed", "f32"]],
	SMSG_OBJECT_DESTROY: [["guid", "u64"]],
	SMSG_MOVE_UPDATE: [["guid", "u64"], ["x", "f32"], ["y", "f32"], ["facing", "u8"], ["moving", "u8"], ["server_tick", "u32"]],
	CMSG_MOVE_INPUT: [["sequence", "u32"], ["direction", "u8"]],
	SMSG_MOVE_ACK: [["sequence", "u32"], ["x", "f32"], ["y", "f32"], ["speed", "f32"]],
	CMSG_CAST_SPELL: [["cast_id", "u32"], ["spell_id", "u32"], ["target_guid", "u64"], ["target_x", "f32"], ["target_y", "f32"]],
	SMSG_SPELL_START: [["caster_guid", "u64"], ["cast_id", "u32"], ["spell_id", "u32"], ["target_guid", "u64"], ["cast_time_ms", "u32"]],
	SMSG_SPELL_GO: [["caster_guid", "u64"], ["cast_id", "u32"], ["spell_id", "u32"], ["targets", "array", [["guid", "u64"]]]],
	SMSG_SPELL_FAILED: [["caster_guid", "u64"], ["cast_id", "u32"], ["spell_id", "u32"], ["reason", "u8"]],
	CMSG_CANCEL_CAST: [["spell_id", "u32"]],
	SMSG_AURA_UPDATE: [["unit_guid", "u64"], ["slot", "u8"], ["spell_id", "u32"], ["caster_guid", "u64"], ["stacks", "u8"], ["duration_ms", "u32"], ["remaining_ms", "u32"], ["flags", "u8"]],
	SMSG_SPELLBOOK: [["spells", "array", [["spell_id", "u32"]]], ["cooldowns", "array", [["spell_id", "u32"], ["remaining_ms", "u32"]]], ["secondary_power", "u8"]],
	CMSG_LEARN_TALENT: [["row", "u8"], ["column", "u8"]],
	SMSG_TALENTS: [["result", "u8"], ["unlocked_rows", "u8"], ["choices", "array", [["row", "u8"], ["column", "u8"], ["spell_id", "u32"]]], ["next_change_ms", "u32"]],
	SMSG_COOLDOWN: [["spell_id", "u32"], ["duration_ms", "u32"], ["category_id", "u32"], ["gcd_ms", "u32"]],
	CMSG_CANCEL_AURA: [["spell_id", "u32"]],
	CMSG_TRAINER_LIST: [["npc_guid", "u64"]],
	SMSG_TRAINER_LIST: [["npc_guid", "u64"], ["spells", "array", [["spell_id", "u32"], ["cost_copper", "u32"], ["required_level", "u8"], ["state", "u8"]]]],
	CMSG_TRAINER_BUY_SPELL: [["npc_guid", "u64"], ["spell_id", "u32"]],
	SMSG_TRAINER_BUY_RESULT: [["spell_id", "u32"], ["result", "u8"]],
}


static func name_of(opcode: int) -> String:
	return NAMES.get(opcode, "UNKNOWN_0x%04X" % opcode)


static func is_known(opcode: int) -> bool:
	return NAMES.has(opcode)
