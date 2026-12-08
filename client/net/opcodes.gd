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

## Resultado de POST /v1/register (CMSG_AUTH_REGISTER, R1-R6). El correo repetido devuelve REGISTER_OK sin crear la cuenta (R5).
enum RegisterResult { REGISTER_OK = 0, REGISTER_USERNAME_TAKEN = 1, REGISTER_INVALID_USERNAME = 2, REGISTER_WEAK_PASSWORD = 3, REGISTER_INVALID_EMAIL = 4, REGISTER_TERMS_REQUIRED = 5, REGISTER_RATE_LIMITED = 6, REGISTER_VERSION_INVALID = 7, REGISTER_SERVER_BUSY = 8 }

## Resultado de las rutas /v1/account/... (SMSG_ACCOUNT_RESULT: contraseña, borrado, exportación y recuperación, R10, R40-R44).
enum AccountResult { ACCOUNT_OK = 0, ACCOUNT_INVALID_PASSWORD = 1, ACCOUNT_WEAK_PASSWORD = 2, ACCOUNT_DELETE_PENDING = 3, ACCOUNT_INVALID_CODE = 4, ACCOUNT_RATE_LIMITED = 5, ACCOUNT_SERVER_BUSY = 6 }

## Postura de un personaje (03, R9-R10): sentado regenera ×1,33 fuera de combate.
enum StandState { STAND_STATE_STAND = 0, STAND_STATE_SIT = 1 }

## De dónde sale la experiencia de SMSG_XP_GAINED (04, R20). Mismo orden que tf::XpSource del servidor.
enum XpGainSource { XP_SOURCE_CREATURE = 0, XP_SOURCE_EXPLORATION = 1, XP_SOURCE_GATHERING = 2, XP_SOURCE_CRAFTING = 3, XP_SOURCE_BREACH_BATTLE = 4, XP_SOURCE_QUEST = 5, XP_SOURCE_GM = 6 }

## Estado de descanso del personaje (04, Descanso): fuera o dentro de una zona de descanso (posada o capital).
enum RestState { REST_STATE_NOT_RESTING = 0, REST_STATE_RESTING = 1 }

## Resultado de un golpe en SMSG_DAMAGE_LOG (05-combate.md, decisión 13). Los hechizos usan NORMAL o CRIT.
enum AttackHitResult { HIT_MISS = 0, HIT_DODGE = 1, HIT_PARRY = 2, HIT_BLOCK = 3, HIT_CRIT = 4, HIT_NORMAL = 5 }

## Motivo de SMSG_ATTACK_SWING_ERROR (05-combate.md). NOT_IN_RANGE se envía como mucho una vez por segundo.
enum AttackSwingError { SWING_NOT_IN_RANGE = 0, SWING_DEAD_TARGET = 1, SWING_CANT_ATTACK = 2, SWING_NO_RANGED_WEAPON = 3 }

## Motivo de SMSG_SPELL_FAILED: validación de CMSG_CAST_SPELL (05, "Validación de un lanzamiento") o interrupción de un lanzamiento en curso.
enum SpellFailReason { SPELL_FAILED_NOT_KNOWN = 0, SPELL_FAILED_GCD_ACTIVE = 1, SPELL_FAILED_ON_COOLDOWN = 2, SPELL_FAILED_NO_POWER = 3, SPELL_FAILED_OUT_OF_RANGE = 4, SPELL_FAILED_BAD_TARGET = 5, SPELL_FAILED_MOVING = 6, SPELL_FAILED_CONTROLLED = 7, SPELL_FAILED_SILENCED = 8, SPELL_FAILED_SCHOOL_LOCKED = 9, SPELL_FAILED_CASTER_DEAD = 10, SPELL_FAILED_TARGET_DEAD = 11, SPELL_FAILED_IN_COMBAT = 12, SPELL_FAILED_ALREADY_CASTING = 13, SPELL_FAILED_REQUIREMENTS = 14, SPELL_FAILED_NO_SECONDARY = 15, SPELL_FAILED_IMMUNE = 16, SPELL_FAILED_INTERRUPTED = 17, SPELL_FAILED_CANCELLED = 18, SPELL_FAILED_MOVED = 19, SPELL_FAILED_PASSIVE = 20, SPELL_FAILED_RATE_LIMITED = 21 }

## Resultado de CMSG_LEARN_TALENT en SMSG_TALENTS (06, R7 y R8). TALENT_INFO = solo información (al entrar o al subir de nivel).
enum TalentResult { TALENT_INFO = 0, TALENT_OK = 1, TALENT_ROW_LOCKED = 2, TALENT_INVALID = 3, TALENT_IN_COMBAT = 4, TALENT_NOT_RESTING = 5, TALENT_TOO_SOON = 6 }

## Estado de cada hechizo en SMSG_TRAINER_LIST.
enum TrainerSpellState { TRAINER_SPELL_AVAILABLE = 0, TRAINER_SPELL_LEVEL_TOO_LOW = 1, TRAINER_SPELL_KNOWN = 2 }

## Resultado de CMSG_TRAINER_BUY_SPELL (06, R5).
enum TrainerBuyResult { TRAINER_BUY_OK = 0, TRAINER_BUY_NOT_ENOUGH_MONEY = 1, TRAINER_BUY_LEVEL_TOO_LOW = 2, TRAINER_BUY_ALREADY_KNOWN = 3, TRAINER_BUY_NOT_AVAILABLE = 4 }

## Quién mató al personaje (07, R2): de él depende la durabilidad y el retraso JcJ.
enum KillerType { KILLER_CREATURE = 0, KILLER_PLAYER = 1, KILLER_ENVIRONMENT = 2 }

## Cómo volvió a la vida el personaje (07, SMSG_RESURRECTED).
enum ResurrectSource { RESURRECT_CORPSE = 0, RESURRECT_SPIRIT_HEALER = 1, RESURRECT_SPELL = 2 }

## Motivo por el que el servidor rechaza una acción de muerte (SMSG_DEATH_ACTION_FAILED).
enum DeathActionError { DEATH_ERR_NOT_CORPSE = 0, DEATH_ERR_NOT_GHOST = 1, DEATH_ERR_NOT_DEAD = 2, DEATH_ERR_TOO_FAR = 3, DEATH_ERR_RECLAIM_DELAY = 4, DEATH_ERR_NO_SPIRIT_HEALER = 5, DEATH_ERR_NO_REQUEST = 6, DEATH_ERR_REQUEST_EXPIRED = 7, DEATH_ERR_RATE_LIMITED = 8 }

## Qué abre cada opción del menú de un PNJ (gossip_menu.action). La ventana la abre el sistema dueño (11, 06, 10, 17, 07, 16, 13) al recibir el evento GossipOptionSelected.
enum GossipAction { GOSSIP_ACTION_CLOSE = 0, GOSSIP_ACTION_OPEN_VENDOR = 1, GOSSIP_ACTION_OPEN_TRAINER = 2, GOSSIP_ACTION_OPEN_BANK = 3, GOSSIP_ACTION_BIND_HOME = 4, GOSSIP_ACTION_SPIRIT_HEAL = 5, GOSSIP_ACTION_QUEST_LIST = 6, GOSSIP_ACTION_OPEN_PROFESSION_TRAINER = 7, GOSSIP_ACTION_OPEN_AUCTION = 8, GOSSIP_ACTION_OPEN_BATTLEMASTER = 9, GOSSIP_ACTION_OPEN_FLIGHT_MASTER = 10, GOSSIP_ACTION_TEXT = 11 }

## Por qué el servidor no abre la conversación con un PNJ (R18).
enum GossipFailure { GOSSIP_FAILED_NOT_FOUND = 0, GOSSIP_FAILED_TOO_FAR = 1, GOSSIP_FAILED_WRONG_FACTION = 2, GOSSIP_FAILED_DEAD = 3, GOSSIP_FAILED_NPC_BUSY = 4, GOSSIP_FAILED_NO_SERVICE = 5, GOSSIP_FAILED_INVALID_OPTION = 6 }

## Reacción de una criatura que el cliente enseña (el "!" de agresión, huida, evasión, petición de ayuda).
enum AiReaction { AI_REACTION_AGGRO = 0, AI_REACTION_FLEE = 1, AI_REACTION_EVADE = 2, AI_REACTION_CALL_HELP = 3 }

## Motivo de SMSG_INVENTORY_ERROR (10-inventario-y-equipo.md, R25). Los textos para el jugador van en la tabla de textos del cliente.
enum InventoryError { INV_ITEM_NOT_FOUND = 0, INV_INVALID_SLOT = 1, INV_WRONG_SLOT = 2, INV_NOT_EQUIPPABLE = 3, INV_CANT_EQUIP_LEVEL = 4, INV_CANT_EQUIP_PROFICIENCY = 5, INV_CANT_EQUIP_IN_COMBAT = 6, INV_CANT_DUAL_WIELD = 7, INV_FULL = 8, INV_BAG_NOT_EMPTY = 9, INV_NOT_A_BAG = 10, INV_INVALID_COUNT = 11, INV_CANT_STACK = 12, INV_CONFIRM_REQUIRED = 13, INV_DEAD = 14, INV_INTERNAL_ERROR = 15 }

## Estado del ciclo de batalla (R3).
enum BattleStatus { BATTLE_OPEN = 0, BATTLE_LOCKED = 1, BATTLE_RESOLVING = 2, BATTLE_PUBLISHED = 3 }

## Lado elegido en una Brecha.
enum BattleSide { BATTLE_SIDE_ATTACK = 0, BATTLE_SIDE_DEFENSE = 1 }

## Modo del druida (R8); los demás envían BATTLE_MODE_NONE.
enum BattleDruidMode { BATTLE_MODE_NONE = 0, BATTLE_MODE_ATTACK = 1, BATTLE_MODE_DEFENSE = 2 }

## Estimación cualitativa del propio bando en una Brecha (R12).
enum BattleEstimate { BATTLE_ESTIMATE_NONE = 0, BATTLE_ESTIMATE_FEW = 1, BATTLE_ESTIMATE_PLENTY = 2, BATTLE_ESTIMATE_MANY = 3 }

## Resultado de CMSG_BATTLE_CHOOSE y CMSG_BATTLE_CANCEL_CHOICE.
enum BattleChoiceResult { BATTLE_CHOICE_OK = 0, BATTLE_CHOICE_LOCKED = 1, BATTLE_CHOICE_LEVEL_TOO_LOW = 2, BATTLE_CHOICE_INVALID_BRECHA = 3, BATTLE_CHOICE_NOT_DISCOVERED = 4, BATTLE_CHOICE_INVALID_SUPPLY = 5, BATTLE_CHOICE_THROTTLED = 6, BATTLE_CHOICE_INVALID_MODE = 7, BATTLE_CHOICE_NO_CHOICE = 8, BATTLE_CHOICE_CANCELLED = 9 }

## Motivo de un cambio de honor en SMSG_HONOR_UPDATE.
enum HonorSource { HONOR_SOURCE_NONE = 0, HONOR_SOURCE_BATTLE = 1, HONOR_SOURCE_KILL = 2, HONOR_SOURCE_DISHONOR = 3, HONOR_SOURCE_OTHER = 4 }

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
const SMSG_UNIT_STATS := 0x0300  # worldserver
const SMSG_UNIT_HEALTH := 0x0301  # worldserver
const CMSG_REQUEST_STATS := 0x0302  # worldserver
const CMSG_STAND_STATE_CHANGE := 0x0303  # worldserver
const SMSG_STAND_STATE_UPDATE := 0x0304  # worldserver
const SMSG_XP_STATE := 0x0400  # worldserver
const SMSG_XP_GAINED := 0x0401  # worldserver
const SMSG_LEVELUP_INFO := 0x0402  # worldserver
const SMSG_LEVELUP_VISUAL := 0x0403  # worldserver
const CMSG_SET_SELECTION := 0x0500  # worldserver
const CMSG_ATTACK_START := 0x0501  # worldserver
const CMSG_ATTACK_STOP := 0x0502  # worldserver
const SMSG_ATTACK_START := 0x0503  # worldserver
const SMSG_ATTACK_STOP := 0x0504  # worldserver
const SMSG_DAMAGE_LOG := 0x0505  # worldserver
const SMSG_ATTACK_SWING_ERROR := 0x0506  # worldserver
const SMSG_COMBAT_STATE := 0x0507  # worldserver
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
const SMSG_PLAYER_DIED := 0x0700  # worldserver
const SMSG_UNIT_DIED := 0x0701  # worldserver
const CMSG_REPOP_REQUEST := 0x0702  # worldserver
const SMSG_DEATH_RELEASE_LOC := 0x0703  # worldserver
const SMSG_CORPSE_LOCATION := 0x0704  # worldserver
const CMSG_RECLAIM_CORPSE := 0x0705  # worldserver
const CMSG_SPIRIT_HEALER_ACTIVATE := 0x0706  # worldserver
const SMSG_RESURRECT_REQUEST := 0x0707  # worldserver
const CMSG_RESURRECT_RESPONSE := 0x0708  # worldserver
const SMSG_RESURRECTED := 0x0709  # worldserver
const SMSG_DEATH_ACTION_FAILED := 0x070A  # worldserver
const CMSG_CREATURE_QUERY := 0x0800  # worldserver
const SMSG_CREATURE_QUERY_RESPONSE := 0x0801  # worldserver
const SMSG_AI_REACTION := 0x0802  # worldserver
const CMSG_GOSSIP_HELLO := 0x0810  # worldserver
const SMSG_GOSSIP_MENU := 0x0811  # worldserver
const CMSG_GOSSIP_SELECT_OPTION := 0x0812  # worldserver
const SMSG_GOSSIP_CLOSE := 0x0813  # worldserver
const SMSG_GOSSIP_FAILED := 0x0814  # worldserver
const CMSG_ITEM_QUERY := 0x0900  # worldserver
const SMSG_ITEM_QUERY_RESPONSE := 0x0901  # worldserver
const SMSG_ITEM_INSTANCE_DATA := 0x0902  # worldserver
const SMSG_DURABILITY_UPDATE := 0x0903  # worldserver
const SMSG_INVENTORY_FULL := 0x0A00  # worldserver
const SMSG_INVENTORY_UPDATE := 0x0A01  # worldserver
const SMSG_INVENTORY_ERROR := 0x0A02  # worldserver
const CMSG_SWAP_ITEM := 0x0A10  # worldserver
const CMSG_SPLIT_ITEM := 0x0A11  # worldserver
const CMSG_EQUIP_ITEM := 0x0A12  # worldserver
const CMSG_AUTOSTORE_ITEM := 0x0A13  # worldserver
const CMSG_DESTROY_ITEM := 0x0A14  # worldserver
const CMSG_BATTLE_STATE_QUERY := 0x1201  # worldserver
const SMSG_BATTLE_STATE := 0x1202  # worldserver
const CMSG_BATTLE_CHOOSE := 0x1203  # worldserver
const CMSG_BATTLE_CANCEL_CHOICE := 0x1204  # worldserver
const SMSG_BATTLE_CHOICE_RESULT := 0x1205  # worldserver
const SMSG_BATTLE_RESULT := 0x1206  # worldserver
const CMSG_BATTLE_CHRONICLE := 0x1207  # worldserver
const SMSG_BATTLE_CHRONICLE := 0x1208  # worldserver
const SMSG_HONOR_UPDATE := 0x1209  # worldserver
const SMSG_BATTLE_BELL_WARNING := 0x120A  # worldserver
const CMSG_SET_CHRONICLE_OPT_IN := 0x120B  # worldserver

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
	SMSG_UNIT_STATS: "SMSG_UNIT_STATS",
	SMSG_UNIT_HEALTH: "SMSG_UNIT_HEALTH",
	CMSG_REQUEST_STATS: "CMSG_REQUEST_STATS",
	CMSG_STAND_STATE_CHANGE: "CMSG_STAND_STATE_CHANGE",
	SMSG_STAND_STATE_UPDATE: "SMSG_STAND_STATE_UPDATE",
	SMSG_XP_STATE: "SMSG_XP_STATE",
	SMSG_XP_GAINED: "SMSG_XP_GAINED",
	SMSG_LEVELUP_INFO: "SMSG_LEVELUP_INFO",
	SMSG_LEVELUP_VISUAL: "SMSG_LEVELUP_VISUAL",
	CMSG_SET_SELECTION: "CMSG_SET_SELECTION",
	CMSG_ATTACK_START: "CMSG_ATTACK_START",
	CMSG_ATTACK_STOP: "CMSG_ATTACK_STOP",
	SMSG_ATTACK_START: "SMSG_ATTACK_START",
	SMSG_ATTACK_STOP: "SMSG_ATTACK_STOP",
	SMSG_DAMAGE_LOG: "SMSG_DAMAGE_LOG",
	SMSG_ATTACK_SWING_ERROR: "SMSG_ATTACK_SWING_ERROR",
	SMSG_COMBAT_STATE: "SMSG_COMBAT_STATE",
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
	SMSG_PLAYER_DIED: "SMSG_PLAYER_DIED",
	SMSG_UNIT_DIED: "SMSG_UNIT_DIED",
	CMSG_REPOP_REQUEST: "CMSG_REPOP_REQUEST",
	SMSG_DEATH_RELEASE_LOC: "SMSG_DEATH_RELEASE_LOC",
	SMSG_CORPSE_LOCATION: "SMSG_CORPSE_LOCATION",
	CMSG_RECLAIM_CORPSE: "CMSG_RECLAIM_CORPSE",
	CMSG_SPIRIT_HEALER_ACTIVATE: "CMSG_SPIRIT_HEALER_ACTIVATE",
	SMSG_RESURRECT_REQUEST: "SMSG_RESURRECT_REQUEST",
	CMSG_RESURRECT_RESPONSE: "CMSG_RESURRECT_RESPONSE",
	SMSG_RESURRECTED: "SMSG_RESURRECTED",
	SMSG_DEATH_ACTION_FAILED: "SMSG_DEATH_ACTION_FAILED",
	CMSG_CREATURE_QUERY: "CMSG_CREATURE_QUERY",
	SMSG_CREATURE_QUERY_RESPONSE: "SMSG_CREATURE_QUERY_RESPONSE",
	SMSG_AI_REACTION: "SMSG_AI_REACTION",
	CMSG_GOSSIP_HELLO: "CMSG_GOSSIP_HELLO",
	SMSG_GOSSIP_MENU: "SMSG_GOSSIP_MENU",
	CMSG_GOSSIP_SELECT_OPTION: "CMSG_GOSSIP_SELECT_OPTION",
	SMSG_GOSSIP_CLOSE: "SMSG_GOSSIP_CLOSE",
	SMSG_GOSSIP_FAILED: "SMSG_GOSSIP_FAILED",
	CMSG_ITEM_QUERY: "CMSG_ITEM_QUERY",
	SMSG_ITEM_QUERY_RESPONSE: "SMSG_ITEM_QUERY_RESPONSE",
	SMSG_ITEM_INSTANCE_DATA: "SMSG_ITEM_INSTANCE_DATA",
	SMSG_DURABILITY_UPDATE: "SMSG_DURABILITY_UPDATE",
	SMSG_INVENTORY_FULL: "SMSG_INVENTORY_FULL",
	SMSG_INVENTORY_UPDATE: "SMSG_INVENTORY_UPDATE",
	SMSG_INVENTORY_ERROR: "SMSG_INVENTORY_ERROR",
	CMSG_SWAP_ITEM: "CMSG_SWAP_ITEM",
	CMSG_SPLIT_ITEM: "CMSG_SPLIT_ITEM",
	CMSG_EQUIP_ITEM: "CMSG_EQUIP_ITEM",
	CMSG_AUTOSTORE_ITEM: "CMSG_AUTOSTORE_ITEM",
	CMSG_DESTROY_ITEM: "CMSG_DESTROY_ITEM",
	CMSG_BATTLE_STATE_QUERY: "CMSG_BATTLE_STATE_QUERY",
	SMSG_BATTLE_STATE: "SMSG_BATTLE_STATE",
	CMSG_BATTLE_CHOOSE: "CMSG_BATTLE_CHOOSE",
	CMSG_BATTLE_CANCEL_CHOICE: "CMSG_BATTLE_CANCEL_CHOICE",
	SMSG_BATTLE_CHOICE_RESULT: "SMSG_BATTLE_CHOICE_RESULT",
	SMSG_BATTLE_RESULT: "SMSG_BATTLE_RESULT",
	CMSG_BATTLE_CHRONICLE: "CMSG_BATTLE_CHRONICLE",
	SMSG_BATTLE_CHRONICLE: "SMSG_BATTLE_CHRONICLE",
	SMSG_HONOR_UPDATE: "SMSG_HONOR_UPDATE",
	SMSG_BATTLE_BELL_WARNING: "SMSG_BATTLE_BELL_WARNING",
	CMSG_SET_CHRONICLE_OPT_IN: "CMSG_SET_CHRONICLE_OPT_IN",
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
	SMSG_UNIT_STATS: STATE_IN_WORLD,
	SMSG_UNIT_HEALTH: STATE_IN_WORLD,
	CMSG_REQUEST_STATS: STATE_IN_WORLD,
	CMSG_STAND_STATE_CHANGE: STATE_IN_WORLD,
	SMSG_STAND_STATE_UPDATE: STATE_IN_WORLD,
	SMSG_XP_STATE: STATE_IN_WORLD,
	SMSG_XP_GAINED: STATE_IN_WORLD,
	SMSG_LEVELUP_INFO: STATE_IN_WORLD,
	SMSG_LEVELUP_VISUAL: STATE_IN_WORLD,
	CMSG_SET_SELECTION: STATE_IN_WORLD,
	CMSG_ATTACK_START: STATE_IN_WORLD,
	CMSG_ATTACK_STOP: STATE_IN_WORLD,
	SMSG_ATTACK_START: STATE_IN_WORLD,
	SMSG_ATTACK_STOP: STATE_IN_WORLD,
	SMSG_DAMAGE_LOG: STATE_IN_WORLD,
	SMSG_ATTACK_SWING_ERROR: STATE_IN_WORLD,
	SMSG_COMBAT_STATE: STATE_IN_WORLD,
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
	SMSG_PLAYER_DIED: STATE_IN_WORLD,
	SMSG_UNIT_DIED: STATE_IN_WORLD,
	CMSG_REPOP_REQUEST: STATE_IN_WORLD,
	SMSG_DEATH_RELEASE_LOC: STATE_IN_WORLD,
	SMSG_CORPSE_LOCATION: STATE_IN_WORLD,
	CMSG_RECLAIM_CORPSE: STATE_IN_WORLD,
	CMSG_SPIRIT_HEALER_ACTIVATE: STATE_IN_WORLD,
	SMSG_RESURRECT_REQUEST: STATE_IN_WORLD,
	CMSG_RESURRECT_RESPONSE: STATE_IN_WORLD,
	SMSG_RESURRECTED: STATE_IN_WORLD,
	SMSG_DEATH_ACTION_FAILED: STATE_IN_WORLD,
	CMSG_CREATURE_QUERY: STATE_IN_WORLD,
	SMSG_CREATURE_QUERY_RESPONSE: STATE_IN_WORLD,
	SMSG_AI_REACTION: STATE_IN_WORLD,
	CMSG_GOSSIP_HELLO: STATE_IN_WORLD,
	SMSG_GOSSIP_MENU: STATE_IN_WORLD,
	CMSG_GOSSIP_SELECT_OPTION: STATE_IN_WORLD,
	SMSG_GOSSIP_CLOSE: STATE_IN_WORLD,
	SMSG_GOSSIP_FAILED: STATE_IN_WORLD,
	CMSG_ITEM_QUERY: STATE_IN_WORLD,
	SMSG_ITEM_QUERY_RESPONSE: STATE_IN_WORLD,
	SMSG_ITEM_INSTANCE_DATA: STATE_IN_WORLD,
	SMSG_DURABILITY_UPDATE: STATE_IN_WORLD,
	SMSG_INVENTORY_FULL: STATE_IN_WORLD,
	SMSG_INVENTORY_UPDATE: STATE_IN_WORLD,
	SMSG_INVENTORY_ERROR: STATE_IN_WORLD,
	CMSG_SWAP_ITEM: STATE_IN_WORLD,
	CMSG_SPLIT_ITEM: STATE_IN_WORLD,
	CMSG_EQUIP_ITEM: STATE_IN_WORLD,
	CMSG_AUTOSTORE_ITEM: STATE_IN_WORLD,
	CMSG_DESTROY_ITEM: STATE_IN_WORLD,
	CMSG_BATTLE_STATE_QUERY: STATE_IN_WORLD,
	SMSG_BATTLE_STATE: STATE_IN_WORLD,
	CMSG_BATTLE_CHOOSE: STATE_IN_WORLD,
	CMSG_BATTLE_CANCEL_CHOICE: STATE_IN_WORLD,
	SMSG_BATTLE_CHOICE_RESULT: STATE_IN_WORLD,
	SMSG_BATTLE_RESULT: STATE_IN_WORLD,
	CMSG_BATTLE_CHRONICLE: STATE_IN_WORLD,
	SMSG_BATTLE_CHRONICLE: STATE_IN_WORLD,
	SMSG_HONOR_UPDATE: STATE_IN_WORLD,
	SMSG_BATTLE_BELL_WARNING: STATE_IN_WORLD,
	CMSG_SET_CHRONICLE_OPT_IN: STATE_IN_WORLD,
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
	SMSG_UNIT_STATS: "worldserver",
	SMSG_UNIT_HEALTH: "worldserver",
	CMSG_REQUEST_STATS: "worldserver",
	CMSG_STAND_STATE_CHANGE: "worldserver",
	SMSG_STAND_STATE_UPDATE: "worldserver",
	SMSG_XP_STATE: "worldserver",
	SMSG_XP_GAINED: "worldserver",
	SMSG_LEVELUP_INFO: "worldserver",
	SMSG_LEVELUP_VISUAL: "worldserver",
	CMSG_SET_SELECTION: "worldserver",
	CMSG_ATTACK_START: "worldserver",
	CMSG_ATTACK_STOP: "worldserver",
	SMSG_ATTACK_START: "worldserver",
	SMSG_ATTACK_STOP: "worldserver",
	SMSG_DAMAGE_LOG: "worldserver",
	SMSG_ATTACK_SWING_ERROR: "worldserver",
	SMSG_COMBAT_STATE: "worldserver",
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
	SMSG_PLAYER_DIED: "worldserver",
	SMSG_UNIT_DIED: "worldserver",
	CMSG_REPOP_REQUEST: "worldserver",
	SMSG_DEATH_RELEASE_LOC: "worldserver",
	SMSG_CORPSE_LOCATION: "worldserver",
	CMSG_RECLAIM_CORPSE: "worldserver",
	CMSG_SPIRIT_HEALER_ACTIVATE: "worldserver",
	SMSG_RESURRECT_REQUEST: "worldserver",
	CMSG_RESURRECT_RESPONSE: "worldserver",
	SMSG_RESURRECTED: "worldserver",
	SMSG_DEATH_ACTION_FAILED: "worldserver",
	CMSG_CREATURE_QUERY: "worldserver",
	SMSG_CREATURE_QUERY_RESPONSE: "worldserver",
	SMSG_AI_REACTION: "worldserver",
	CMSG_GOSSIP_HELLO: "worldserver",
	SMSG_GOSSIP_MENU: "worldserver",
	CMSG_GOSSIP_SELECT_OPTION: "worldserver",
	SMSG_GOSSIP_CLOSE: "worldserver",
	SMSG_GOSSIP_FAILED: "worldserver",
	CMSG_ITEM_QUERY: "worldserver",
	SMSG_ITEM_QUERY_RESPONSE: "worldserver",
	SMSG_ITEM_INSTANCE_DATA: "worldserver",
	SMSG_DURABILITY_UPDATE: "worldserver",
	SMSG_INVENTORY_FULL: "worldserver",
	SMSG_INVENTORY_UPDATE: "worldserver",
	SMSG_INVENTORY_ERROR: "worldserver",
	CMSG_SWAP_ITEM: "worldserver",
	CMSG_SPLIT_ITEM: "worldserver",
	CMSG_EQUIP_ITEM: "worldserver",
	CMSG_AUTOSTORE_ITEM: "worldserver",
	CMSG_DESTROY_ITEM: "worldserver",
	CMSG_BATTLE_STATE_QUERY: "worldserver",
	SMSG_BATTLE_STATE: "worldserver",
	CMSG_BATTLE_CHOOSE: "worldserver",
	CMSG_BATTLE_CANCEL_CHOICE: "worldserver",
	SMSG_BATTLE_CHOICE_RESULT: "worldserver",
	SMSG_BATTLE_RESULT: "worldserver",
	CMSG_BATTLE_CHRONICLE: "worldserver",
	SMSG_BATTLE_CHRONICLE: "worldserver",
	SMSG_HONOR_UPDATE: "worldserver",
	SMSG_BATTLE_BELL_WARNING: "worldserver",
	CMSG_SET_CHRONICLE_OPT_IN: "worldserver",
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
	SMSG_UNIT_STATS: [["power_type", "u8"], ["secondary_power_type", "u8"], ["stats", "array", [["base", "u32"], ["total", "u32"]]], ["max_health", "u32"], ["max_power", "u32"], ["armor", "u32"], ["attack_power", "u32"], ["ranged_attack_power", "u32"], ["spell_power", "u32"], ["crit_melee", "f32"], ["crit_ranged", "f32"], ["crit_spell", "f32"], ["dodge", "f32"], ["parry", "f32"], ["block", "f32"], ["block_value", "u32"], ["haste", "f32"], ["hit_melee", "f32"], ["hit_spell", "f32"], ["mana_per_5", "u32"], ["resistances", "array", [["value", "i32"]]]],
	SMSG_UNIT_HEALTH: [["guid", "u64"], ["health", "u32"], ["max_health", "u32"], ["power_type", "u8"], ["power", "u32"], ["max_power", "u32"], ["secondary_power", "u8"]],
	CMSG_REQUEST_STATS: [],
	CMSG_STAND_STATE_CHANGE: [["state", "u8"]],
	SMSG_STAND_STATE_UPDATE: [["guid", "u64"], ["state", "u8"]],
	SMSG_XP_STATE: [["level", "u8"], ["max_level", "u8"], ["xp", "u32"], ["xp_to_next", "u32"], ["rest_xp", "u32"], ["rest_state", "u8"]],
	SMSG_XP_GAINED: [["amount", "u32"], ["source", "u8"], ["source_ref", "u64"], ["rest_bonus", "u32"], ["racial_bonus", "u32"], ["group_bonus", "u32"], ["xp", "u32"], ["rest_xp", "u32"]],
	SMSG_LEVELUP_INFO: [["new_level", "u8"], ["health_delta", "i32"], ["power_delta", "i32"], ["stat_deltas", "array", [["delta", "i32"]]], ["new_spells_available", "u8"], ["talent_points", "u8"]],
	SMSG_LEVELUP_VISUAL: [["guid", "u64"], ["new_level", "u8"]],
	CMSG_SET_SELECTION: [["target_guid", "u64"]],
	CMSG_ATTACK_START: [["target_guid", "u64"], ["ranged", "u8"]],
	CMSG_ATTACK_STOP: [],
	SMSG_ATTACK_START: [["attacker_guid", "u64"], ["victim_guid", "u64"]],
	SMSG_ATTACK_STOP: [["attacker_guid", "u64"], ["victim_guid", "u64"]],
	SMSG_DAMAGE_LOG: [["attacker_guid", "u64"], ["victim_guid", "u64"], ["spell_id", "u32"], ["amount", "u32"], ["school", "u8"], ["hit_result", "u8"], ["critical", "u8"], ["blocked", "u32"], ["overkill", "u32"]],
	SMSG_ATTACK_SWING_ERROR: [["reason", "u8"]],
	SMSG_COMBAT_STATE: [["in_combat", "u8"]],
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
	SMSG_PLAYER_DIED: [["killer_guid", "u64"], ["killer_type", "u8"], ["durability_lost_pct", "u8"], ["auto_release_in_ms", "u32"]],
	SMSG_UNIT_DIED: [["guid", "u64"], ["killer_guid", "u64"]],
	CMSG_REPOP_REQUEST: [],
	SMSG_DEATH_RELEASE_LOC: [["map_id", "u32"], ["x", "f32"], ["y", "f32"]],
	SMSG_CORPSE_LOCATION: [["map_id", "u32"], ["x", "f32"], ["y", "f32"], ["reclaim_in_ms", "u32"]],
	CMSG_RECLAIM_CORPSE: [],
	CMSG_SPIRIT_HEALER_ACTIVATE: [["npc_guid", "u64"]],
	SMSG_RESURRECT_REQUEST: [["caster_guid", "u64"], ["caster_name", "string"], ["spell_id", "u32"], ["expires_in_ms", "u32"]],
	CMSG_RESURRECT_RESPONSE: [["caster_guid", "u64"], ["accept", "u8"]],
	SMSG_RESURRECTED: [["map_id", "u32"], ["x", "f32"], ["y", "f32"], ["health", "u32"], ["power", "u32"], ["source", "u8"]],
	SMSG_DEATH_ACTION_FAILED: [["error", "u8"], ["wait_ms", "u32"]],
	CMSG_CREATURE_QUERY: [["entry", "u32"]],
	SMSG_CREATURE_QUERY_RESPONSE: [["entry", "u32"], ["found", "u8"], ["name", "string"], ["subname", "string"], ["creature_type", "u8"], ["family", "string"], ["rank", "u8"], ["sprite_key", "string"], ["combat_radius", "f32"], ["npc_flags", "u32"]],
	SMSG_AI_REACTION: [["guid", "u64"], ["reaction", "u8"]],
	CMSG_GOSSIP_HELLO: [["npc_guid", "u64"]],
	SMSG_GOSSIP_MENU: [["npc_guid", "u64"], ["text_key", "string"], ["options", "array", [["index", "u8"], ["action", "u8"], ["text_key", "string"]]]],
	CMSG_GOSSIP_SELECT_OPTION: [["npc_guid", "u64"], ["option_index", "u8"]],
	SMSG_GOSSIP_CLOSE: [["npc_guid", "u64"]],
	SMSG_GOSSIP_FAILED: [["npc_guid", "u64"], ["reason", "u8"]],
	CMSG_ITEM_QUERY: [["entry", "u32"]],
	SMSG_ITEM_QUERY_RESPONSE: [["entry", "u32"], ["found", "u8"], ["name", "string"], ["description", "string"], ["quality", "u8"], ["item_class", "u8"], ["item_subclass", "u8"], ["inventory_type", "u8"], ["item_level", "u16"], ["required_level", "u8"], ["allowed_classes", "u32"], ["allowed_races", "u32"], ["bonding", "u8"], ["max_stack", "u32"], ["max_count", "u16"], ["unique_equipped", "u8"], ["bag_slots", "u8"], ["buy_price", "u32"], ["sell_price", "u32"], ["armor", "u32"], ["block", "u32"], ["damage_min", "u32"], ["damage_max", "u32"], ["weapon_speed_ms", "u32"], ["max_durability", "u32"], ["stats", "array", [["type", "u8"], ["value", "i32"]]], ["icon_key", "string"], ["display_id", "u32"], ["flags", "u32"]],
	SMSG_ITEM_INSTANCE_DATA: [["item_guid", "u64"], ["entry", "u32"], ["count", "u32"], ["durability", "u32"], ["max_durability", "u32"], ["bound", "u8"], ["charges", "u16"], ["creator_guid", "u64"]],
	SMSG_DURABILITY_UPDATE: [["items", "array", [["item_guid", "u64"], ["durability", "u32"], ["max_durability", "u32"]]]],
	SMSG_INVENTORY_FULL: [["containers", "array", [["container", "u8"], ["size", "u8"]]], ["slots", "array", [["container", "u8"], ["slot", "u8"], ["item_guid", "u64"], ["item_id", "u32"], ["count", "u32"]]]],
	SMSG_INVENTORY_UPDATE: [["request_id", "u32"], ["containers", "array", [["container", "u8"], ["size", "u8"]]], ["slots", "array", [["container", "u8"], ["slot", "u8"], ["item_guid", "u64"], ["item_id", "u32"], ["count", "u32"]]]],
	SMSG_INVENTORY_ERROR: [["request_id", "u32"], ["error", "u8"]],
	CMSG_SWAP_ITEM: [["request_id", "u32"], ["src_container", "u8"], ["src_slot", "u8"], ["src_item_guid", "u64"], ["dst_container", "u8"], ["dst_slot", "u8"], ["dst_item_guid", "u64"]],
	CMSG_SPLIT_ITEM: [["request_id", "u32"], ["src_container", "u8"], ["src_slot", "u8"], ["src_item_guid", "u64"], ["dst_container", "u8"], ["dst_slot", "u8"], ["count", "u32"]],
	CMSG_EQUIP_ITEM: [["request_id", "u32"], ["src_container", "u8"], ["src_slot", "u8"], ["src_item_guid", "u64"]],
	CMSG_AUTOSTORE_ITEM: [["request_id", "u32"], ["src_container", "u8"], ["src_slot", "u8"], ["src_item_guid", "u64"]],
	CMSG_DESTROY_ITEM: [["request_id", "u32"], ["container", "u8"], ["slot", "u8"], ["item_guid", "u64"], ["count", "u32"], ["confirm", "u8"]],
	CMSG_BATTLE_STATE_QUERY: [],
	SMSG_BATTLE_STATE: [["battle_id", "u32"], ["status", "u8"], ["bell_at_utc", "u64"], ["seconds_left", "u32"], ["brechas", "array", [["brecha_id", "u32"], ["region_id", "u32"], ["owner", "u8"], ["category_id", "u16"], ["in_grace", "u8"], ["can_attack", "u8"], ["can_defend", "u8"], ["own_estimate", "u8"]]], ["choice_brecha_id", "u32"], ["choice_side", "u8"], ["choice_mode", "u8"], ["choice_supplies", "array", [["item_id", "u32"]]]],
	CMSG_BATTLE_CHOOSE: [["brecha_id", "u32"], ["side", "u8"], ["druid_mode", "u8"], ["supplies", "array", [["item_id", "u32"]]]],
	CMSG_BATTLE_CANCEL_CHOICE: [],
	SMSG_BATTLE_CHOICE_RESULT: [["result", "u8"], ["battle_id", "u32"], ["brecha_id", "u32"], ["side", "u8"], ["druid_mode", "u8"]],
	SMSG_BATTLE_RESULT: [["battle_id", "u32"], ["brechas", "array", [["brecha_id", "u32"], ["old_owner", "u8"], ["new_owner", "u8"], ["attackers", "u8"], ["defenders", "u8"]]], ["participated", "u8"], ["brecha_id", "u32"], ["won", "u8"], ["fallen", "u8"], ["xp", "u32"], ["honor", "u32"], ["items", "u8"]],
	CMSG_BATTLE_CHRONICLE: [["battle_id", "u32"]],
	SMSG_BATTLE_CHRONICLE: [["battle_id", "u32"], ["found", "u8"], ["text", "string"]],
	SMSG_HONOR_UPDATE: [["honor_total", "u32"], ["honor_season", "u32"], ["honorable_kills_total", "u32"], ["honorable_kills_today", "u32"], ["delta", "i32"], ["source", "u8"], ["victim_name", "string"], ["dr_percent", "u8"]],
	SMSG_BATTLE_BELL_WARNING: [["minutes_left", "u8"]],
	CMSG_SET_CHRONICLE_OPT_IN: [["enabled", "u8"]],
}


static func name_of(opcode: int) -> String:
	return NAMES.get(opcode, "UNKNOWN_0x%04X" % opcode)


static func is_known(opcode: int) -> bool:
	return NAMES.has(opcode)
