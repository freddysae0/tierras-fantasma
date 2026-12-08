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

## Recurso de clase (03-atributos-y-recursos.md): maná, ira, foco, energía.
enum PowerType { POWER_MANA = 0, POWER_RAGE = 1, POWER_FOCUS = 2, POWER_ENERGY = 3 }

## Atributos primarios (03-atributos-y-recursos.md).
enum StatType { STAT_STRENGTH = 0, STAT_AGILITY = 1, STAT_STAMINA = 2, STAT_INTELLECT = 3, STAT_SPIRIT = 4 }

## Origen de la experiencia (04-experiencia-y-niveles.md).
enum XpGainSource { XP_CREATURE = 0, XP_EXPLORATION = 1, XP_GATHERING = 2, XP_CRAFTING = 3, XP_BREACH_BATTLE = 4, XP_QUEST = 5 }

## Estado de descanso (04-experiencia-y-niveles.md).
enum RestState { REST_NONE = 0, REST_RESTED = 1 }

## Calidad de un objeto (09): color del nombre.
enum ItemQuality { QUALITY_POOR = 0, QUALITY_COMMON = 1, QUALITY_UNCOMMON = 2, QUALITY_RARE = 3, QUALITY_EPIC = 4 }

## Por qué llega un objeto nuevo al inventario (09).
enum ItemPushReason { PUSH_LOOT = 0, PUSH_PURCHASE = 1, PUSH_CRAFT = 2, PUSH_QUEST = 3, PUSH_MAIL = 4, PUSH_GATHER = 5, PUSH_GM = 6 }

## Motivo de SMSG_INVENTORY_CHANGE_FAILURE (10).
enum InventoryError { INV_ITEM_NOT_FOUND = 0, INV_CANT_EQUIP_LEVEL = 1, INV_CANT_EQUIP_PROFICIENCY = 2, INV_CANT_EQUIP_IN_COMBAT = 3, INV_FULL = 4, INV_BAG_NOT_EMPTY = 5, INV_WRONG_BAG_TYPE = 6, INV_ITEM_LOCKED = 7, INV_BANK_CLOSED = 8, INV_WRONG_SLOT = 9, INV_CANT_DUAL_WIELD = 10, INV_SPLIT_INVALID = 11, INV_CONFIRM_REQUIRED = 12, INV_THROTTLED = 13 }

## Tipo de mensaje de chat (14-chat.md).
enum ChatType { CHAT_SAY = 0, CHAT_YELL = 1, CHAT_EMOTE = 2, CHAT_WHISPER = 3, CHAT_PARTY = 4, CHAT_RAID = 5, CHAT_GUILD = 6, CHAT_OFFICER = 7, CHAT_CHANNEL = 8, CHAT_WHISPER_INFORM = 9, CHAT_SYSTEM = 10 }

## Motivo de SMSG_CHAT_RESTRICTED (14-chat.md).
enum ChatRestriction { CHAT_MUTED = 0, CHAT_THROTTLED = 1, CHAT_DUPLICATE = 2, CHAT_FILTERED = 3, CHAT_TOO_LONG = 4, CHAT_NEW_CHARACTER = 5, CHAT_NOT_IN_TRADE_AREA = 6, CHAT_READ_ONLY_CHANNEL = 7, CHAT_INVALID_LINK = 8, CHAT_NO_REPLY_TARGET = 9 }

## Tipo de SMSG_SERVER_MESSAGE (14-chat.md).
enum ServerMessageKind { SERVER_ANNOUNCE = 0, SERVER_SHUTDOWN = 1, SERVER_BELL_WARNING = 2 }

## Resultado de CMSG_CHAT_REPORT (14-chat.md).
enum ChatReportResult { REPORT_RECEIVED = 0, REPORT_INVALID_MESSAGE = 1, REPORT_ALREADY_REPORTED = 2, REPORT_THROTTLED = 3 }

## Estado del ciclo de batalla (18-brechas-y-jcj.md, R3).
enum BattleStatus { BATTLE_OPEN = 0, BATTLE_LOCKED = 1, BATTLE_RESOLVING = 2, BATTLE_PUBLISHED = 3, BATTLE_FAILED = 4 }

## Lado elegido en una Brecha (18-brechas-y-jcj.md).
enum BattleSide { SIDE_NONE = 0, SIDE_ATTACK = 1, SIDE_DEFEND = 2 }

## Estimación cualitativa del propio bando (R12).
enum BattleEstimate { ESTIMATE_FEW = 0, ESTIMATE_SOME = 1, ESTIMATE_MANY = 2 }

## Resultado de CMSG_BATTLE_CHOOSE / CANCEL (18-brechas-y-jcj.md).
enum BattleChoiceResult { CHOICE_OK = 0, CHOICE_LOCKED = 1, CHOICE_LEVEL_TOO_LOW = 2, CHOICE_INVALID_BRECHA = 3, CHOICE_NOT_DISCOVERED = 4, CHOICE_INVALID_SUPPLY = 5, CHOICE_THROTTLED = 6 }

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
const SMSG_HEALTH_UPDATE := 0x0301  # worldserver
const SMSG_POWER_UPDATE := 0x0302  # worldserver
const SMSG_STATS_UPDATE := 0x0303  # worldserver
const CMSG_REQUEST_STATS := 0x0304  # worldserver
const SMSG_XP_STATE := 0x0401  # worldserver
const SMSG_XP_GAINED := 0x0402  # worldserver
const SMSG_LEVELUP_INFO := 0x0403  # worldserver
const CMSG_ITEM_QUERY := 0x0901  # worldserver
const SMSG_ITEM_QUERY_RESPONSE := 0x0902  # worldserver
const SMSG_ITEM_PUSH_RESULT := 0x0903  # worldserver
const SMSG_DURABILITY_UPDATE := 0x0904  # worldserver
const SMSG_INVENTORY_SNAPSHOT := 0x0A01  # worldserver
const SMSG_INVENTORY_DELTA := 0x0A02  # worldserver
const SMSG_INVENTORY_CHANGE_FAILURE := 0x0A03  # worldserver
const CMSG_SWAP_ITEM := 0x0A04  # worldserver
const CMSG_SPLIT_ITEM := 0x0A05  # worldserver
const CMSG_AUTOEQUIP_ITEM := 0x0A06  # worldserver
const CMSG_AUTOSTORE_ITEM := 0x0A07  # worldserver
const CMSG_DESTROY_ITEM := 0x0A08  # worldserver
const CMSG_MESSAGECHAT := 0x0E01  # worldserver
const SMSG_MESSAGECHAT := 0x0E02  # worldserver
const SMSG_CHAT_PLAYER_NOT_AVAILABLE := 0x0E03  # worldserver
const SMSG_CHAT_RESTRICTED := 0x0E04  # worldserver
const CMSG_CHAT_REPORT := 0x0E05  # worldserver
const SMSG_CHAT_REPORT_RESULT := 0x0E06  # worldserver
const SMSG_SERVER_MESSAGE := 0x0E07  # worldserver
const CMSG_BATTLE_STATE_QUERY := 0x1201  # worldserver
const SMSG_BATTLE_STATE := 0x1202  # worldserver
const CMSG_BATTLE_CHOOSE := 0x1203  # worldserver
const CMSG_BATTLE_CANCEL := 0x1204  # worldserver
const SMSG_BATTLE_CHOICE_RESULT := 0x1205  # worldserver
const SMSG_BATTLE_BELL_WARNING := 0x1206  # worldserver
const SMSG_BATTLE_RESULT := 0x1207  # worldserver
const CMSG_BATTLE_CHRONICLE_QUERY := 0x1208  # worldserver
const SMSG_BATTLE_CHRONICLE := 0x1209  # worldserver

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
	SMSG_HEALTH_UPDATE: "SMSG_HEALTH_UPDATE",
	SMSG_POWER_UPDATE: "SMSG_POWER_UPDATE",
	SMSG_STATS_UPDATE: "SMSG_STATS_UPDATE",
	CMSG_REQUEST_STATS: "CMSG_REQUEST_STATS",
	SMSG_XP_STATE: "SMSG_XP_STATE",
	SMSG_XP_GAINED: "SMSG_XP_GAINED",
	SMSG_LEVELUP_INFO: "SMSG_LEVELUP_INFO",
	CMSG_ITEM_QUERY: "CMSG_ITEM_QUERY",
	SMSG_ITEM_QUERY_RESPONSE: "SMSG_ITEM_QUERY_RESPONSE",
	SMSG_ITEM_PUSH_RESULT: "SMSG_ITEM_PUSH_RESULT",
	SMSG_DURABILITY_UPDATE: "SMSG_DURABILITY_UPDATE",
	SMSG_INVENTORY_SNAPSHOT: "SMSG_INVENTORY_SNAPSHOT",
	SMSG_INVENTORY_DELTA: "SMSG_INVENTORY_DELTA",
	SMSG_INVENTORY_CHANGE_FAILURE: "SMSG_INVENTORY_CHANGE_FAILURE",
	CMSG_SWAP_ITEM: "CMSG_SWAP_ITEM",
	CMSG_SPLIT_ITEM: "CMSG_SPLIT_ITEM",
	CMSG_AUTOEQUIP_ITEM: "CMSG_AUTOEQUIP_ITEM",
	CMSG_AUTOSTORE_ITEM: "CMSG_AUTOSTORE_ITEM",
	CMSG_DESTROY_ITEM: "CMSG_DESTROY_ITEM",
	CMSG_MESSAGECHAT: "CMSG_MESSAGECHAT",
	SMSG_MESSAGECHAT: "SMSG_MESSAGECHAT",
	SMSG_CHAT_PLAYER_NOT_AVAILABLE: "SMSG_CHAT_PLAYER_NOT_AVAILABLE",
	SMSG_CHAT_RESTRICTED: "SMSG_CHAT_RESTRICTED",
	CMSG_CHAT_REPORT: "CMSG_CHAT_REPORT",
	SMSG_CHAT_REPORT_RESULT: "SMSG_CHAT_REPORT_RESULT",
	SMSG_SERVER_MESSAGE: "SMSG_SERVER_MESSAGE",
	CMSG_BATTLE_STATE_QUERY: "CMSG_BATTLE_STATE_QUERY",
	SMSG_BATTLE_STATE: "SMSG_BATTLE_STATE",
	CMSG_BATTLE_CHOOSE: "CMSG_BATTLE_CHOOSE",
	CMSG_BATTLE_CANCEL: "CMSG_BATTLE_CANCEL",
	SMSG_BATTLE_CHOICE_RESULT: "SMSG_BATTLE_CHOICE_RESULT",
	SMSG_BATTLE_BELL_WARNING: "SMSG_BATTLE_BELL_WARNING",
	SMSG_BATTLE_RESULT: "SMSG_BATTLE_RESULT",
	CMSG_BATTLE_CHRONICLE_QUERY: "CMSG_BATTLE_CHRONICLE_QUERY",
	SMSG_BATTLE_CHRONICLE: "SMSG_BATTLE_CHRONICLE",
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
	SMSG_HEALTH_UPDATE: STATE_IN_WORLD,
	SMSG_POWER_UPDATE: STATE_IN_WORLD,
	SMSG_STATS_UPDATE: STATE_IN_WORLD,
	CMSG_REQUEST_STATS: STATE_IN_WORLD,
	SMSG_XP_STATE: STATE_IN_WORLD,
	SMSG_XP_GAINED: STATE_IN_WORLD,
	SMSG_LEVELUP_INFO: STATE_IN_WORLD,
	CMSG_ITEM_QUERY: STATE_IN_WORLD,
	SMSG_ITEM_QUERY_RESPONSE: STATE_IN_WORLD,
	SMSG_ITEM_PUSH_RESULT: STATE_IN_WORLD,
	SMSG_DURABILITY_UPDATE: STATE_IN_WORLD,
	SMSG_INVENTORY_SNAPSHOT: STATE_IN_WORLD,
	SMSG_INVENTORY_DELTA: STATE_IN_WORLD,
	SMSG_INVENTORY_CHANGE_FAILURE: STATE_IN_WORLD,
	CMSG_SWAP_ITEM: STATE_IN_WORLD,
	CMSG_SPLIT_ITEM: STATE_IN_WORLD,
	CMSG_AUTOEQUIP_ITEM: STATE_IN_WORLD,
	CMSG_AUTOSTORE_ITEM: STATE_IN_WORLD,
	CMSG_DESTROY_ITEM: STATE_IN_WORLD,
	CMSG_MESSAGECHAT: STATE_IN_WORLD,
	SMSG_MESSAGECHAT: STATE_IN_WORLD,
	SMSG_CHAT_PLAYER_NOT_AVAILABLE: STATE_IN_WORLD,
	SMSG_CHAT_RESTRICTED: STATE_IN_WORLD,
	CMSG_CHAT_REPORT: STATE_IN_WORLD,
	SMSG_CHAT_REPORT_RESULT: STATE_IN_WORLD,
	SMSG_SERVER_MESSAGE: STATE_IN_WORLD,
	CMSG_BATTLE_STATE_QUERY: STATE_IN_WORLD,
	SMSG_BATTLE_STATE: STATE_IN_WORLD,
	CMSG_BATTLE_CHOOSE: STATE_IN_WORLD,
	CMSG_BATTLE_CANCEL: STATE_IN_WORLD,
	SMSG_BATTLE_CHOICE_RESULT: STATE_IN_WORLD,
	SMSG_BATTLE_BELL_WARNING: STATE_IN_WORLD,
	SMSG_BATTLE_RESULT: STATE_IN_WORLD,
	CMSG_BATTLE_CHRONICLE_QUERY: STATE_IN_WORLD,
	SMSG_BATTLE_CHRONICLE: STATE_IN_WORLD,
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
	SMSG_HEALTH_UPDATE: "worldserver",
	SMSG_POWER_UPDATE: "worldserver",
	SMSG_STATS_UPDATE: "worldserver",
	CMSG_REQUEST_STATS: "worldserver",
	SMSG_XP_STATE: "worldserver",
	SMSG_XP_GAINED: "worldserver",
	SMSG_LEVELUP_INFO: "worldserver",
	CMSG_ITEM_QUERY: "worldserver",
	SMSG_ITEM_QUERY_RESPONSE: "worldserver",
	SMSG_ITEM_PUSH_RESULT: "worldserver",
	SMSG_DURABILITY_UPDATE: "worldserver",
	SMSG_INVENTORY_SNAPSHOT: "worldserver",
	SMSG_INVENTORY_DELTA: "worldserver",
	SMSG_INVENTORY_CHANGE_FAILURE: "worldserver",
	CMSG_SWAP_ITEM: "worldserver",
	CMSG_SPLIT_ITEM: "worldserver",
	CMSG_AUTOEQUIP_ITEM: "worldserver",
	CMSG_AUTOSTORE_ITEM: "worldserver",
	CMSG_DESTROY_ITEM: "worldserver",
	CMSG_MESSAGECHAT: "worldserver",
	SMSG_MESSAGECHAT: "worldserver",
	SMSG_CHAT_PLAYER_NOT_AVAILABLE: "worldserver",
	SMSG_CHAT_RESTRICTED: "worldserver",
	CMSG_CHAT_REPORT: "worldserver",
	SMSG_CHAT_REPORT_RESULT: "worldserver",
	SMSG_SERVER_MESSAGE: "worldserver",
	CMSG_BATTLE_STATE_QUERY: "worldserver",
	SMSG_BATTLE_STATE: "worldserver",
	CMSG_BATTLE_CHOOSE: "worldserver",
	CMSG_BATTLE_CANCEL: "worldserver",
	SMSG_BATTLE_CHOICE_RESULT: "worldserver",
	SMSG_BATTLE_BELL_WARNING: "worldserver",
	SMSG_BATTLE_RESULT: "worldserver",
	CMSG_BATTLE_CHRONICLE_QUERY: "worldserver",
	SMSG_BATTLE_CHRONICLE: "worldserver",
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
	SMSG_HEALTH_UPDATE: [["guid", "u64"], ["current", "u32"], ["max", "u32"]],
	SMSG_POWER_UPDATE: [["guid", "u64"], ["power_type", "u8"], ["current", "u32"], ["max", "u32"]],
	SMSG_STATS_UPDATE: [["stats", "array", [["stat", "u8"], ["base", "i32"], ["total", "i32"]]], ["attack_power", "i32"], ["spell_power", "i32"], ["armor", "i32"], ["crit_milli", "i32"], ["dodge_milli", "i32"]],
	CMSG_REQUEST_STATS: [],
	SMSG_XP_STATE: [["level", "u8"], ["xp", "u32"], ["xp_to_next", "u32"], ["rest_xp", "u32"], ["rest_state", "u8"]],
	SMSG_XP_GAINED: [["amount", "u32"], ["source", "u8"], ["source_ref", "u64"], ["rest_bonus", "u32"], ["racial_bonus", "u32"], ["group_bonus", "u32"]],
	SMSG_LEVELUP_INFO: [["new_level", "u8"], ["health_delta", "u32"], ["power_delta", "u32"], ["new_spells_available", "u8"], ["talent_point", "u8"]],
	CMSG_ITEM_QUERY: [["entry", "u32"]],
	SMSG_ITEM_QUERY_RESPONSE: [["entry", "u32"], ["name", "string"], ["quality", "u8"], ["item_class", "u8"], ["item_subclass", "u8"], ["inventory_type", "u8"], ["required_level", "u8"], ["item_level", "u16"], ["max_stack", "u16"], ["sell_price", "u32"], ["icon", "string"], ["display_id", "u32"], ["armor", "u32"], ["damage_min", "u32"], ["damage_max", "u32"], ["delay_ms", "u16"], ["max_durability", "u16"], ["bonding", "u8"], ["stats", "array", [["stat", "u8"], ["value", "i32"]]], ["description", "string"]],
	SMSG_ITEM_PUSH_RESULT: [["item_guid", "u64"], ["entry", "u32"], ["count", "u16"], ["reason", "u8"], ["container", "u8"], ["slot", "u8"]],
	SMSG_DURABILITY_UPDATE: [["items", "array", [["item_guid", "u64"], ["durability", "u16"]]]],
	SMSG_INVENTORY_SNAPSHOT: [["slots", "array", [["container", "u8"], ["slot", "u8"], ["item_guid", "u64"], ["entry", "u32"], ["count", "u16"], ["durability", "u16"], ["max_durability", "u16"], ["bound", "u8"]]]],
	SMSG_INVENTORY_DELTA: [["request_id", "u32"], ["changes", "array", [["container", "u8"], ["slot", "u8"], ["item_guid", "u64"], ["entry", "u32"], ["count", "u16"], ["durability", "u16"], ["max_durability", "u16"], ["bound", "u8"]]]],
	SMSG_INVENTORY_CHANGE_FAILURE: [["request_id", "u32"], ["error", "u8"]],
	CMSG_SWAP_ITEM: [["request_id", "u32"], ["src_container", "u8"], ["src_slot", "u8"], ["src_item_guid", "u64"], ["dst_container", "u8"], ["dst_slot", "u8"], ["dst_item_guid", "u64"]],
	CMSG_SPLIT_ITEM: [["request_id", "u32"], ["src_container", "u8"], ["src_slot", "u8"], ["src_item_guid", "u64"], ["dst_container", "u8"], ["dst_slot", "u8"], ["count", "u16"]],
	CMSG_AUTOEQUIP_ITEM: [["request_id", "u32"], ["src_container", "u8"], ["src_slot", "u8"], ["src_item_guid", "u64"], ["confirm_bind", "u8"]],
	CMSG_AUTOSTORE_ITEM: [["request_id", "u32"], ["src_container", "u8"], ["src_slot", "u8"], ["src_item_guid", "u64"]],
	CMSG_DESTROY_ITEM: [["request_id", "u32"], ["container", "u8"], ["slot", "u8"], ["item_guid", "u64"], ["count", "u16"], ["confirm", "u8"]],
	CMSG_MESSAGECHAT: [["chat_type", "u8"], ["target_name", "string"], ["channel_id", "u32"], ["text", "string"]],
	SMSG_MESSAGECHAT: [["message_id", "u64"], ["chat_type", "u8"], ["channel_id", "u32"], ["sender_guid", "u64"], ["sender_name", "string"], ["sender_flags", "u8"], ["language_garbled", "u8"], ["text", "string"]],
	SMSG_CHAT_PLAYER_NOT_AVAILABLE: [["target_name", "string"]],
	SMSG_CHAT_RESTRICTED: [["reason", "u8"], ["seconds_left", "u32"]],
	CMSG_CHAT_REPORT: [["message_id", "u64"], ["category", "u8"], ["comment", "string"]],
	SMSG_CHAT_REPORT_RESULT: [["result", "u8"]],
	SMSG_SERVER_MESSAGE: [["kind", "u8"], ["text_key", "string"], ["text", "string"]],
	CMSG_BATTLE_STATE_QUERY: [],
	SMSG_BATTLE_STATE: [["battle_id", "u32"], ["status", "u8"], ["bell_at_utc", "u64"], ["seconds_left", "u32"], ["brechas", "array", [["brecha_id", "u32"], ["region_name", "string"], ["owner", "u8"], ["category_id", "u16"], ["grace", "u8"], ["estimate", "u8"], ["can_attack", "u8"], ["can_defend", "u8"]]], ["choice_brecha_id", "u32"], ["choice_side", "u8"]],
	CMSG_BATTLE_CHOOSE: [["brecha_id", "u32"], ["side", "u8"], ["druid_mode", "u8"], ["supplies", "array", [["item_guid", "u64"]]]],
	CMSG_BATTLE_CANCEL: [],
	SMSG_BATTLE_CHOICE_RESULT: [["result", "u8"], ["brecha_id", "u32"], ["side", "u8"]],
	SMSG_BATTLE_BELL_WARNING: [["minutes_left", "u8"]],
	SMSG_BATTLE_RESULT: [["battle_id", "u32"], ["brechas", "array", [["brecha_id", "u32"], ["region_name", "string"], ["old_owner", "u8"], ["new_owner", "u8"]]], ["participated", "u8"], ["fell", "u8"], ["xp", "u32"], ["honor", "u32"]],
	CMSG_BATTLE_CHRONICLE_QUERY: [["battle_id", "u32"]],
	SMSG_BATTLE_CHRONICLE: [["battle_id", "u32"], ["text", "string"]],
}


static func name_of(opcode: int) -> String:
	return NAMES.get(opcode, "UNKNOWN_0x%04X" % opcode)


static func is_known(opcode: int) -> bool:
	return NAMES.has(opcode)
