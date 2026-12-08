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

## Resultado de un golpe en SMSG_DAMAGE_LOG (05-combate.md, decisión 13). Los hechizos usan NORMAL o CRIT.
enum AttackHitResult { HIT_MISS = 0, HIT_DODGE = 1, HIT_PARRY = 2, HIT_BLOCK = 3, HIT_CRIT = 4, HIT_NORMAL = 5 }

## Motivo de SMSG_ATTACK_SWING_ERROR (05-combate.md). NOT_IN_RANGE se envía como mucho una vez por segundo.
enum AttackSwingError { SWING_NOT_IN_RANGE = 0, SWING_DEAD_TARGET = 1, SWING_CANT_ATTACK = 2, SWING_NO_RANGED_WEAPON = 3 }

## Motivo de SMSG_INVENTORY_ERROR (10-inventario-y-equipo.md, R25). Los textos para el jugador van en la tabla de textos del cliente.
enum InventoryError { INV_ITEM_NOT_FOUND = 0, INV_INVALID_SLOT = 1, INV_WRONG_SLOT = 2, INV_NOT_EQUIPPABLE = 3, INV_CANT_EQUIP_LEVEL = 4, INV_CANT_EQUIP_PROFICIENCY = 5, INV_CANT_EQUIP_IN_COMBAT = 6, INV_CANT_DUAL_WIELD = 7, INV_FULL = 8, INV_BAG_NOT_EMPTY = 9, INV_NOT_A_BAG = 10, INV_INVALID_COUNT = 11, INV_CANT_STACK = 12, INV_CONFIRM_REQUIRED = 13, INV_DEAD = 14, INV_INTERNAL_ERROR = 15 }

## Acción de SMSG_VENDOR_RESULT (11).
enum VendorAction { VENDOR_ACTION_LIST = 0, VENDOR_ACTION_BUY = 1, VENDOR_ACTION_SELL = 2, VENDOR_ACTION_BUYBACK = 3, VENDOR_ACTION_REPAIR = 4 }

## Resultado de una operación con un vendedor (11, R5-R14).
enum VendorResult { VENDOR_OK = 0, VENDOR_NOT_ENOUGH_MONEY = 1, VENDOR_OUT_OF_STOCK = 2, VENDOR_INV_FULL = 3, VENDOR_PRICE_CHANGED = 4, VENDOR_MONEY_CAP = 5, VENDOR_CANT_SELL = 6, VENDOR_TOO_FAR = 7, VENDOR_NOT_A_VENDOR = 8, VENDOR_NOT_SOLD_HERE = 9, VENDOR_ITEM_LOCKED = 10, VENDOR_BAD_COUNT = 11, VENDOR_BUYBACK_EMPTY = 12, VENDOR_NOTHING_TO_REPAIR = 13, VENDOR_ITEM_NOT_FOUND = 14 }

## Motivo de un cambio de moneda (11); mismo orden que tf::MoneyReason.
enum MoneyReasonCode { MONEY_LOOT = 0, MONEY_VENDOR_BUY = 1, MONEY_VENDOR_SELL = 2, MONEY_REPAIR = 3, MONEY_TRADE = 4, MONEY_MAIL = 5, MONEY_AUCTION = 6, MONEY_QUEST = 7, MONEY_TRAINING = 8, MONEY_BREACH = 9, MONEY_GM = 10, MONEY_OTHER = 11, MONEY_VENDOR_BUYBACK = 12 }

## Estado de la ventana de comercio (11).
enum TradeStatus { TRADE_PROPOSED = 0, TRADE_OPEN = 1, TRADE_ACCEPTED_BY_OTHER = 2, TRADE_COMPLETE = 3, TRADE_CANCELLED = 4 }

## Motivo de un rechazo o una cancelación del comercio (11, R15-R24).
enum TradeReason { TRADE_REASON_NONE = 0, TRADE_REASON_TARGET_NOT_FOUND = 1, TRADE_REASON_TOO_FAR = 2, TRADE_REASON_OTHER_FACTION = 3, TRADE_REASON_BUSY = 4, TRADE_REASON_IGNORED = 5, TRADE_REASON_DEAD = 6, TRADE_REASON_IN_COMBAT = 7, TRADE_REASON_RATE_LIMITED = 8, TRADE_REASON_SELF = 9, TRADE_REASON_BAD_TRADE = 10, TRADE_REASON_ITEM_BOUND = 11, TRADE_REASON_ITEM_NOT_FOUND = 12, TRADE_REASON_NOT_ENOUGH_MONEY = 13, TRADE_REASON_ACCEPT_LOCKED = 14, TRADE_REASON_CANCELLED = 15, TRADE_REASON_DECLINED = 16, TRADE_REASON_LOGGED_OUT = 17, TRADE_REASON_TIMEOUT = 18, TRADE_REASON_INV_FULL = 19, TRADE_REASON_MONEY_CAP = 20, TRADE_REASON_COMMIT_FAILED = 21, TRADE_REASON_OPENED_VENDOR = 22, TRADE_REASON_INVENTORY_CHANGED = 23, TRADE_REASON_BAD_SLOT = 24 }

## Tipo de carta (11).
enum MailType { MAIL_PLAYER = 0, MAIL_SYSTEM = 1, MAIL_AUCTION = 2, MAIL_BATTLE = 3 }

## Acción de SMSG_MAIL_RESULT (11).
enum MailAction { MAIL_ACTION_TAKE_ITEM = 0, MAIL_ACTION_TAKE_MONEY = 1, MAIL_ACTION_DELETE = 2 }

## Resultado de una acción del correo (11, R30-R31).
enum MailResult { MAIL_OK = 0, MAIL_NOT_FOUND = 1, MAIL_INV_FULL = 2, MAIL_MONEY_CAP = 3, MAIL_NOT_EMPTY = 4, MAIL_TOO_FAR = 5, MAIL_BUSY = 6 }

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
const CMSG_SET_SELECTION := 0x0500  # worldserver
const CMSG_ATTACK_START := 0x0501  # worldserver
const CMSG_ATTACK_STOP := 0x0502  # worldserver
const SMSG_ATTACK_START := 0x0503  # worldserver
const SMSG_ATTACK_STOP := 0x0504  # worldserver
const SMSG_DAMAGE_LOG := 0x0505  # worldserver
const SMSG_ATTACK_SWING_ERROR := 0x0506  # worldserver
const SMSG_COMBAT_STATE := 0x0507  # worldserver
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
const CMSG_LIST_INVENTORY := 0x0B01  # worldserver
const SMSG_LIST_INVENTORY := 0x0B02  # worldserver
const CMSG_BUY_ITEM := 0x0B03  # worldserver
const CMSG_SELL_ITEM := 0x0B04  # worldserver
const CMSG_BUYBACK_ITEM := 0x0B05  # worldserver
const CMSG_REPAIR_ITEM := 0x0B06  # worldserver
const SMSG_VENDOR_RESULT := 0x0B07  # worldserver
const SMSG_BUYBACK_LIST := 0x0B08  # worldserver
const SMSG_MONEY_UPDATE := 0x0B09  # worldserver
const CMSG_INITIATE_TRADE := 0x0B20  # worldserver
const CMSG_BEGIN_TRADE := 0x0B21  # worldserver
const CMSG_SET_TRADE_ITEM := 0x0B22  # worldserver
const CMSG_CLEAR_TRADE_ITEM := 0x0B23  # worldserver
const CMSG_SET_TRADE_MONEY := 0x0B24  # worldserver
const CMSG_ACCEPT_TRADE := 0x0B25  # worldserver
const CMSG_UNACCEPT_TRADE := 0x0B26  # worldserver
const CMSG_CANCEL_TRADE := 0x0B27  # worldserver
const SMSG_TRADE_STATUS := 0x0B28  # worldserver
const SMSG_TRADE_UPDATE := 0x0B29  # worldserver
const CMSG_GET_MAIL_LIST := 0x0B40  # worldserver
const SMSG_MAIL_LIST := 0x0B41  # worldserver
const CMSG_MAIL_TAKE_ITEM := 0x0B42  # worldserver
const CMSG_MAIL_TAKE_MONEY := 0x0B43  # worldserver
const CMSG_MAIL_DELETE := 0x0B44  # worldserver
const SMSG_MAIL_RESULT := 0x0B45  # worldserver
const SMSG_NEW_MAIL := 0x0B46  # worldserver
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
	CMSG_SET_SELECTION: "CMSG_SET_SELECTION",
	CMSG_ATTACK_START: "CMSG_ATTACK_START",
	CMSG_ATTACK_STOP: "CMSG_ATTACK_STOP",
	SMSG_ATTACK_START: "SMSG_ATTACK_START",
	SMSG_ATTACK_STOP: "SMSG_ATTACK_STOP",
	SMSG_DAMAGE_LOG: "SMSG_DAMAGE_LOG",
	SMSG_ATTACK_SWING_ERROR: "SMSG_ATTACK_SWING_ERROR",
	SMSG_COMBAT_STATE: "SMSG_COMBAT_STATE",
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
	CMSG_LIST_INVENTORY: "CMSG_LIST_INVENTORY",
	SMSG_LIST_INVENTORY: "SMSG_LIST_INVENTORY",
	CMSG_BUY_ITEM: "CMSG_BUY_ITEM",
	CMSG_SELL_ITEM: "CMSG_SELL_ITEM",
	CMSG_BUYBACK_ITEM: "CMSG_BUYBACK_ITEM",
	CMSG_REPAIR_ITEM: "CMSG_REPAIR_ITEM",
	SMSG_VENDOR_RESULT: "SMSG_VENDOR_RESULT",
	SMSG_BUYBACK_LIST: "SMSG_BUYBACK_LIST",
	SMSG_MONEY_UPDATE: "SMSG_MONEY_UPDATE",
	CMSG_INITIATE_TRADE: "CMSG_INITIATE_TRADE",
	CMSG_BEGIN_TRADE: "CMSG_BEGIN_TRADE",
	CMSG_SET_TRADE_ITEM: "CMSG_SET_TRADE_ITEM",
	CMSG_CLEAR_TRADE_ITEM: "CMSG_CLEAR_TRADE_ITEM",
	CMSG_SET_TRADE_MONEY: "CMSG_SET_TRADE_MONEY",
	CMSG_ACCEPT_TRADE: "CMSG_ACCEPT_TRADE",
	CMSG_UNACCEPT_TRADE: "CMSG_UNACCEPT_TRADE",
	CMSG_CANCEL_TRADE: "CMSG_CANCEL_TRADE",
	SMSG_TRADE_STATUS: "SMSG_TRADE_STATUS",
	SMSG_TRADE_UPDATE: "SMSG_TRADE_UPDATE",
	CMSG_GET_MAIL_LIST: "CMSG_GET_MAIL_LIST",
	SMSG_MAIL_LIST: "SMSG_MAIL_LIST",
	CMSG_MAIL_TAKE_ITEM: "CMSG_MAIL_TAKE_ITEM",
	CMSG_MAIL_TAKE_MONEY: "CMSG_MAIL_TAKE_MONEY",
	CMSG_MAIL_DELETE: "CMSG_MAIL_DELETE",
	SMSG_MAIL_RESULT: "SMSG_MAIL_RESULT",
	SMSG_NEW_MAIL: "SMSG_NEW_MAIL",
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
	CMSG_SET_SELECTION: STATE_IN_WORLD,
	CMSG_ATTACK_START: STATE_IN_WORLD,
	CMSG_ATTACK_STOP: STATE_IN_WORLD,
	SMSG_ATTACK_START: STATE_IN_WORLD,
	SMSG_ATTACK_STOP: STATE_IN_WORLD,
	SMSG_DAMAGE_LOG: STATE_IN_WORLD,
	SMSG_ATTACK_SWING_ERROR: STATE_IN_WORLD,
	SMSG_COMBAT_STATE: STATE_IN_WORLD,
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
	CMSG_LIST_INVENTORY: STATE_IN_WORLD,
	SMSG_LIST_INVENTORY: STATE_IN_WORLD,
	CMSG_BUY_ITEM: STATE_IN_WORLD,
	CMSG_SELL_ITEM: STATE_IN_WORLD,
	CMSG_BUYBACK_ITEM: STATE_IN_WORLD,
	CMSG_REPAIR_ITEM: STATE_IN_WORLD,
	SMSG_VENDOR_RESULT: STATE_IN_WORLD,
	SMSG_BUYBACK_LIST: STATE_IN_WORLD,
	SMSG_MONEY_UPDATE: STATE_IN_WORLD,
	CMSG_INITIATE_TRADE: STATE_IN_WORLD,
	CMSG_BEGIN_TRADE: STATE_IN_WORLD,
	CMSG_SET_TRADE_ITEM: STATE_IN_WORLD,
	CMSG_CLEAR_TRADE_ITEM: STATE_IN_WORLD,
	CMSG_SET_TRADE_MONEY: STATE_IN_WORLD,
	CMSG_ACCEPT_TRADE: STATE_IN_WORLD,
	CMSG_UNACCEPT_TRADE: STATE_IN_WORLD,
	CMSG_CANCEL_TRADE: STATE_IN_WORLD,
	SMSG_TRADE_STATUS: STATE_IN_WORLD,
	SMSG_TRADE_UPDATE: STATE_IN_WORLD,
	CMSG_GET_MAIL_LIST: STATE_IN_WORLD,
	SMSG_MAIL_LIST: STATE_IN_WORLD,
	CMSG_MAIL_TAKE_ITEM: STATE_IN_WORLD,
	CMSG_MAIL_TAKE_MONEY: STATE_IN_WORLD,
	CMSG_MAIL_DELETE: STATE_IN_WORLD,
	SMSG_MAIL_RESULT: STATE_IN_WORLD,
	SMSG_NEW_MAIL: STATE_IN_WORLD,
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
	CMSG_SET_SELECTION: "worldserver",
	CMSG_ATTACK_START: "worldserver",
	CMSG_ATTACK_STOP: "worldserver",
	SMSG_ATTACK_START: "worldserver",
	SMSG_ATTACK_STOP: "worldserver",
	SMSG_DAMAGE_LOG: "worldserver",
	SMSG_ATTACK_SWING_ERROR: "worldserver",
	SMSG_COMBAT_STATE: "worldserver",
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
	CMSG_LIST_INVENTORY: "worldserver",
	SMSG_LIST_INVENTORY: "worldserver",
	CMSG_BUY_ITEM: "worldserver",
	CMSG_SELL_ITEM: "worldserver",
	CMSG_BUYBACK_ITEM: "worldserver",
	CMSG_REPAIR_ITEM: "worldserver",
	SMSG_VENDOR_RESULT: "worldserver",
	SMSG_BUYBACK_LIST: "worldserver",
	SMSG_MONEY_UPDATE: "worldserver",
	CMSG_INITIATE_TRADE: "worldserver",
	CMSG_BEGIN_TRADE: "worldserver",
	CMSG_SET_TRADE_ITEM: "worldserver",
	CMSG_CLEAR_TRADE_ITEM: "worldserver",
	CMSG_SET_TRADE_MONEY: "worldserver",
	CMSG_ACCEPT_TRADE: "worldserver",
	CMSG_UNACCEPT_TRADE: "worldserver",
	CMSG_CANCEL_TRADE: "worldserver",
	SMSG_TRADE_STATUS: "worldserver",
	SMSG_TRADE_UPDATE: "worldserver",
	CMSG_GET_MAIL_LIST: "worldserver",
	SMSG_MAIL_LIST: "worldserver",
	CMSG_MAIL_TAKE_ITEM: "worldserver",
	CMSG_MAIL_TAKE_MONEY: "worldserver",
	CMSG_MAIL_DELETE: "worldserver",
	SMSG_MAIL_RESULT: "worldserver",
	SMSG_NEW_MAIL: "worldserver",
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
	CMSG_SET_SELECTION: [["target_guid", "u64"]],
	CMSG_ATTACK_START: [["target_guid", "u64"], ["ranged", "u8"]],
	CMSG_ATTACK_STOP: [],
	SMSG_ATTACK_START: [["attacker_guid", "u64"], ["victim_guid", "u64"]],
	SMSG_ATTACK_STOP: [["attacker_guid", "u64"], ["victim_guid", "u64"]],
	SMSG_DAMAGE_LOG: [["attacker_guid", "u64"], ["victim_guid", "u64"], ["spell_id", "u32"], ["amount", "u32"], ["school", "u8"], ["hit_result", "u8"], ["critical", "u8"], ["blocked", "u32"], ["overkill", "u32"]],
	SMSG_ATTACK_SWING_ERROR: [["reason", "u8"]],
	SMSG_COMBAT_STATE: [["in_combat", "u8"]],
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
	CMSG_LIST_INVENTORY: [["vendor_guid", "u64"]],
	SMSG_LIST_INVENTORY: [["vendor_guid", "u64"], ["can_repair", "u8"], ["items", "array", [["item_entry", "u32"], ["price", "u32"], ["stock", "i32"], ["batch", "u32"]]]],
	CMSG_BUY_ITEM: [["request_id", "u32"], ["vendor_guid", "u64"], ["item_entry", "u32"], ["count", "u32"], ["expected_total", "u64"]],
	CMSG_SELL_ITEM: [["request_id", "u32"], ["vendor_guid", "u64"], ["item_entry", "u32"], ["count", "u32"]],
	CMSG_BUYBACK_ITEM: [["request_id", "u32"], ["vendor_guid", "u64"], ["buyback_slot", "u8"]],
	CMSG_REPAIR_ITEM: [["request_id", "u32"], ["vendor_guid", "u64"], ["item_guid", "u64"]],
	SMSG_VENDOR_RESULT: [["request_id", "u32"], ["action", "u8"], ["result", "u8"], ["item_entry", "u32"], ["count", "u32"], ["money", "u64"]],
	SMSG_BUYBACK_LIST: [["items", "array", [["buyback_slot", "u8"], ["item_entry", "u32"], ["count", "u32"], ["price", "u32"]]]],
	SMSG_MONEY_UPDATE: [["money", "u64"], ["delta", "u64"], ["delta_negative", "u8"], ["reason", "u8"]],
	CMSG_INITIATE_TRADE: [["target_guid", "u64"]],
	CMSG_BEGIN_TRADE: [["trade_id", "u64"]],
	CMSG_SET_TRADE_ITEM: [["trade_id", "u64"], ["trade_slot", "u8"], ["item_entry", "u32"], ["count", "u32"]],
	CMSG_CLEAR_TRADE_ITEM: [["trade_id", "u64"], ["trade_slot", "u8"]],
	CMSG_SET_TRADE_MONEY: [["trade_id", "u64"], ["amount", "u64"]],
	CMSG_ACCEPT_TRADE: [["trade_id", "u64"], ["revision", "u32"]],
	CMSG_UNACCEPT_TRADE: [["trade_id", "u64"]],
	CMSG_CANCEL_TRADE: [["trade_id", "u64"]],
	SMSG_TRADE_STATUS: [["trade_id", "u64"], ["status", "u8"], ["reason", "u8"], ["other_guid", "u64"]],
	SMSG_TRADE_UPDATE: [["trade_id", "u64"], ["revision", "u32"], ["accept_unlock_in_ms", "u32"], ["my_money", "u64"], ["my_accepted", "u8"], ["my_items", "array", [["trade_slot", "u8"], ["item_entry", "u32"], ["count", "u32"]]], ["their_money", "u64"], ["their_accepted", "u8"], ["their_items", "array", [["trade_slot", "u8"], ["item_entry", "u32"], ["count", "u32"]]]],
	CMSG_GET_MAIL_LIST: [["mailbox_guid", "u64"]],
	SMSG_MAIL_LIST: [["mails", "array", [["mail_id", "u64"], ["type", "u8"], ["sender_guid", "u64"], ["subject", "string"], ["body", "string"], ["money", "u64"], ["expires_in_s", "u32"], ["read", "u8"]]], ["attachments", "array", [["mail_id", "u64"], ["attachment_id", "u64"], ["item_entry", "u32"], ["count", "u32"]]]],
	CMSG_MAIL_TAKE_ITEM: [["request_id", "u32"], ["mailbox_guid", "u64"], ["mail_id", "u64"], ["attachment_id", "u64"]],
	CMSG_MAIL_TAKE_MONEY: [["request_id", "u32"], ["mailbox_guid", "u64"], ["mail_id", "u64"]],
	CMSG_MAIL_DELETE: [["request_id", "u32"], ["mailbox_guid", "u64"], ["mail_id", "u64"]],
	SMSG_MAIL_RESULT: [["request_id", "u32"], ["action", "u8"], ["result", "u8"], ["mail_id", "u64"]],
	SMSG_NEW_MAIL: [["unread", "u32"]],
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
