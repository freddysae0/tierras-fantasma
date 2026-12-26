// GENERADO por tools/protocol/gen.py a partir de shared/protocol/opcodes*.json. No lo edites a mano.
#pragma once

#include <cstdint>

namespace tf {

constexpr std::uint32_t kProtocolVersion = 3;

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

// Resultado de POST /v1/register (CMSG_AUTH_REGISTER, R1-R6). El correo repetido devuelve REGISTER_OK sin crear la cuenta (R5).
enum class RegisterResult : std::uint8_t {
    REGISTER_OK = 0,
    REGISTER_USERNAME_TAKEN = 1,
    REGISTER_INVALID_USERNAME = 2,
    REGISTER_WEAK_PASSWORD = 3,
    REGISTER_INVALID_EMAIL = 4,
    REGISTER_TERMS_REQUIRED = 5,
    REGISTER_RATE_LIMITED = 6,
    REGISTER_VERSION_INVALID = 7,
    REGISTER_SERVER_BUSY = 8,
};

// Resultado de las rutas /v1/account/... (SMSG_ACCOUNT_RESULT: contraseña, borrado, exportación y recuperación, R10, R40-R44).
enum class AccountResult : std::uint8_t {
    ACCOUNT_OK = 0,
    ACCOUNT_INVALID_PASSWORD = 1,
    ACCOUNT_WEAK_PASSWORD = 2,
    ACCOUNT_DELETE_PENDING = 3,
    ACCOUNT_INVALID_CODE = 4,
    ACCOUNT_RATE_LIMITED = 5,
    ACCOUNT_SERVER_BUSY = 6,
};

// Postura de un personaje (03, R9-R10): sentado regenera ×1,33 fuera de combate.
enum class StandState : std::uint8_t {
    STAND_STATE_STAND = 0,
    STAND_STATE_SIT = 1,
};

// De dónde sale la experiencia de SMSG_XP_GAINED (04, R20). Mismo orden que tf::XpSource del servidor.
enum class XpGainSource : std::uint8_t {
    XP_SOURCE_CREATURE = 0,
    XP_SOURCE_EXPLORATION = 1,
    XP_SOURCE_GATHERING = 2,
    XP_SOURCE_CRAFTING = 3,
    XP_SOURCE_BREACH_BATTLE = 4,
    XP_SOURCE_QUEST = 5,
    XP_SOURCE_GM = 6,
};

// Estado de descanso del personaje (04, Descanso): fuera o dentro de una zona de descanso (posada o capital).
enum class RestState : std::uint8_t {
    REST_STATE_NOT_RESTING = 0,
    REST_STATE_RESTING = 1,
};

// Resultado de un golpe en SMSG_DAMAGE_LOG (05-combate.md, decisión 13). Los hechizos usan NORMAL o CRIT.
enum class AttackHitResult : std::uint8_t {
    HIT_MISS = 0,
    HIT_DODGE = 1,
    HIT_PARRY = 2,
    HIT_BLOCK = 3,
    HIT_CRIT = 4,
    HIT_NORMAL = 5,
};

// Motivo de SMSG_ATTACK_SWING_ERROR (05-combate.md). NOT_IN_RANGE se envía como mucho una vez por segundo.
enum class AttackSwingError : std::uint8_t {
    SWING_NOT_IN_RANGE = 0,
    SWING_DEAD_TARGET = 1,
    SWING_CANT_ATTACK = 2,
    SWING_NO_RANGED_WEAPON = 3,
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

// Quién mató al personaje (07, R2): de él depende la durabilidad y el retraso JcJ.
enum class KillerType : std::uint8_t {
    KILLER_CREATURE = 0,
    KILLER_PLAYER = 1,
    KILLER_ENVIRONMENT = 2,
};

// Cómo volvió a la vida el personaje (07, SMSG_RESURRECTED).
enum class ResurrectSource : std::uint8_t {
    RESURRECT_CORPSE = 0,
    RESURRECT_SPIRIT_HEALER = 1,
    RESURRECT_SPELL = 2,
};

// Motivo por el que el servidor rechaza una acción de muerte (SMSG_DEATH_ACTION_FAILED).
enum class DeathActionError : std::uint8_t {
    DEATH_ERR_NOT_CORPSE = 0,
    DEATH_ERR_NOT_GHOST = 1,
    DEATH_ERR_NOT_DEAD = 2,
    DEATH_ERR_TOO_FAR = 3,
    DEATH_ERR_RECLAIM_DELAY = 4,
    DEATH_ERR_NO_SPIRIT_HEALER = 5,
    DEATH_ERR_NO_REQUEST = 6,
    DEATH_ERR_REQUEST_EXPIRED = 7,
    DEATH_ERR_RATE_LIMITED = 8,
};

// Forma de un área avisada.
enum class GroundShape : std::uint8_t {
    GROUND_CIRCLE = 0,
    GROUND_RING = 1,
    GROUND_LINE = 2,
    GROUND_CONE = 3,
    GROUND_TILES = 4,
};

// Aspecto de un área avisada. GROUND_SAFE marca un sitio seguro, no un peligro.
enum class GroundStyle : std::uint8_t {
    GROUND_DANGER = 0,
    GROUND_SAFE = 1,
    GROUND_FIRE = 2,
    GROUND_POISON = 3,
    GROUND_WATER = 4,
    GROUND_SHADOW = 5,
    GROUND_HOLY = 6,
    GROUND_INK = 7,
};

// Estado del combate contra un jefe.
enum class EncounterState : std::uint8_t {
    ENCOUNTER_START = 0,
    ENCOUNTER_PHASE = 1,
    ENCOUNTER_WON = 2,
    ENCOUNTER_RESET = 3,
};

// Qué abre cada opción del menú de un PNJ (gossip_menu.action). La ventana la abre el sistema dueño (11, 06, 10, 17, 07, 16, 13) al recibir el evento GossipOptionSelected.
enum class GossipAction : std::uint8_t {
    GOSSIP_ACTION_CLOSE = 0,
    GOSSIP_ACTION_OPEN_VENDOR = 1,
    GOSSIP_ACTION_OPEN_TRAINER = 2,
    GOSSIP_ACTION_OPEN_BANK = 3,
    GOSSIP_ACTION_BIND_HOME = 4,
    GOSSIP_ACTION_SPIRIT_HEAL = 5,
    GOSSIP_ACTION_QUEST_LIST = 6,
    GOSSIP_ACTION_OPEN_PROFESSION_TRAINER = 7,
    GOSSIP_ACTION_OPEN_AUCTION = 8,
    GOSSIP_ACTION_OPEN_BATTLEMASTER = 9,
    GOSSIP_ACTION_OPEN_FLIGHT_MASTER = 10,
    GOSSIP_ACTION_TEXT = 11,
    GOSSIP_ACTION_OPEN_SHIPS = 12,
};

// Por qué el servidor no abre la conversación con un PNJ (R18).
enum class GossipFailure : std::uint8_t {
    GOSSIP_FAILED_NOT_FOUND = 0,
    GOSSIP_FAILED_TOO_FAR = 1,
    GOSSIP_FAILED_WRONG_FACTION = 2,
    GOSSIP_FAILED_DEAD = 3,
    GOSSIP_FAILED_NPC_BUSY = 4,
    GOSSIP_FAILED_NO_SERVICE = 5,
    GOSSIP_FAILED_INVALID_OPTION = 6,
};

// Reacción de una criatura que el cliente enseña (el "!" de agresión, huida, evasión, petición de ayuda).
enum class AiReaction : std::uint8_t {
    AI_REACTION_AGGRO = 0,
    AI_REACTION_FLEE = 1,
    AI_REACTION_EVADE = 2,
    AI_REACTION_CALL_HELP = 3,
};

// Cómo trata una criatura a quien se le acerca (R9): huye y nunca pega, solo se defiende o ataca primero. El cliente la usa para el color del nombre.
enum class CreatureDisposition : std::uint8_t {
    CREATURE_PASSIVE = 0,
    CREATURE_DEFENSIVE = 1,
    CREATURE_AGGRESSIVE = 2,
};

// Respuesta a CMSG_USE_ITEM (09, "Usar un objeto"). Con USE_ITEM_CAST_FAILED, reason dice por qué (SpellFailReason); con las demás vale 0.
enum class UseItemResult : std::uint8_t {
    USE_ITEM_OK = 0,
    USE_ITEM_NOT_FOUND = 1,
    USE_ITEM_NO_EFFECT = 2,
    USE_ITEM_REQUIREMENTS = 3,
    USE_ITEM_CONFIRM_BIND = 4,
    USE_ITEM_LOCKED = 5,
    USE_ITEM_CAST_FAILED = 6,
};

// Motivo de SMSG_INVENTORY_ERROR (10-inventario-y-equipo.md, R25). Los textos para el jugador van en la tabla de textos del cliente.
enum class InventoryError : std::uint8_t {
    INV_ITEM_NOT_FOUND = 0,
    INV_INVALID_SLOT = 1,
    INV_WRONG_SLOT = 2,
    INV_NOT_EQUIPPABLE = 3,
    INV_CANT_EQUIP_LEVEL = 4,
    INV_CANT_EQUIP_PROFICIENCY = 5,
    INV_CANT_EQUIP_IN_COMBAT = 6,
    INV_CANT_DUAL_WIELD = 7,
    INV_FULL = 8,
    INV_BAG_NOT_EMPTY = 9,
    INV_NOT_A_BAG = 10,
    INV_INVALID_COUNT = 11,
    INV_CANT_STACK = 12,
    INV_CONFIRM_REQUIRED = 13,
    INV_DEAD = 14,
    INV_INTERNAL_ERROR = 15,
};

// Acción de SMSG_VENDOR_RESULT (11).
enum class VendorAction : std::uint8_t {
    VENDOR_ACTION_LIST = 0,
    VENDOR_ACTION_BUY = 1,
    VENDOR_ACTION_SELL = 2,
    VENDOR_ACTION_BUYBACK = 3,
    VENDOR_ACTION_REPAIR = 4,
};

// Resultado de una operación con un vendedor (11, R5-R14).
enum class VendorResult : std::uint8_t {
    VENDOR_OK = 0,
    VENDOR_NOT_ENOUGH_MONEY = 1,
    VENDOR_OUT_OF_STOCK = 2,
    VENDOR_INV_FULL = 3,
    VENDOR_PRICE_CHANGED = 4,
    VENDOR_MONEY_CAP = 5,
    VENDOR_CANT_SELL = 6,
    VENDOR_TOO_FAR = 7,
    VENDOR_NOT_A_VENDOR = 8,
    VENDOR_NOT_SOLD_HERE = 9,
    VENDOR_ITEM_LOCKED = 10,
    VENDOR_BAD_COUNT = 11,
    VENDOR_BUYBACK_EMPTY = 12,
    VENDOR_NOTHING_TO_REPAIR = 13,
    VENDOR_ITEM_NOT_FOUND = 14,
};

// Motivo de un cambio de moneda (11); mismo orden que tf::MoneyReason.
enum class MoneyReasonCode : std::uint8_t {
    MONEY_LOOT = 0,
    MONEY_VENDOR_BUY = 1,
    MONEY_VENDOR_SELL = 2,
    MONEY_REPAIR = 3,
    MONEY_TRADE = 4,
    MONEY_MAIL = 5,
    MONEY_AUCTION = 6,
    MONEY_QUEST = 7,
    MONEY_TRAINING = 8,
    MONEY_BREACH = 9,
    MONEY_GM = 10,
    MONEY_OTHER = 11,
    MONEY_VENDOR_BUYBACK = 12,
};

// Estado de la ventana de comercio (11).
enum class TradeStatus : std::uint8_t {
    TRADE_PROPOSED = 0,
    TRADE_OPEN = 1,
    TRADE_ACCEPTED_BY_OTHER = 2,
    TRADE_COMPLETE = 3,
    TRADE_CANCELLED = 4,
};

// Motivo de un rechazo o una cancelación del comercio (11, R15-R24).
enum class TradeReason : std::uint8_t {
    TRADE_REASON_NONE = 0,
    TRADE_REASON_TARGET_NOT_FOUND = 1,
    TRADE_REASON_TOO_FAR = 2,
    TRADE_REASON_OTHER_FACTION = 3,
    TRADE_REASON_BUSY = 4,
    TRADE_REASON_IGNORED = 5,
    TRADE_REASON_DEAD = 6,
    TRADE_REASON_IN_COMBAT = 7,
    TRADE_REASON_RATE_LIMITED = 8,
    TRADE_REASON_SELF = 9,
    TRADE_REASON_BAD_TRADE = 10,
    TRADE_REASON_ITEM_BOUND = 11,
    TRADE_REASON_ITEM_NOT_FOUND = 12,
    TRADE_REASON_NOT_ENOUGH_MONEY = 13,
    TRADE_REASON_ACCEPT_LOCKED = 14,
    TRADE_REASON_CANCELLED = 15,
    TRADE_REASON_DECLINED = 16,
    TRADE_REASON_LOGGED_OUT = 17,
    TRADE_REASON_TIMEOUT = 18,
    TRADE_REASON_INV_FULL = 19,
    TRADE_REASON_MONEY_CAP = 20,
    TRADE_REASON_COMMIT_FAILED = 21,
    TRADE_REASON_OPENED_VENDOR = 22,
    TRADE_REASON_INVENTORY_CHANGED = 23,
    TRADE_REASON_BAD_SLOT = 24,
};

// Tipo de carta (11).
enum class MailType : std::uint8_t {
    MAIL_PLAYER = 0,
    MAIL_SYSTEM = 1,
    MAIL_AUCTION = 2,
    MAIL_BATTLE = 3,
};

// Acción de SMSG_MAIL_RESULT (11).
enum class MailAction : std::uint8_t {
    MAIL_ACTION_TAKE_ITEM = 0,
    MAIL_ACTION_TAKE_MONEY = 1,
    MAIL_ACTION_DELETE = 2,
};

// Resultado de una acción del correo (11, R30-R31).
enum class MailResult : std::uint8_t {
    MAIL_OK = 0,
    MAIL_NOT_FOUND = 1,
    MAIL_INV_FULL = 2,
    MAIL_MONEY_CAP = 3,
    MAIL_NOT_EMPTY = 4,
    MAIL_TOO_FAR = 5,
    MAIL_BUSY = 6,
};

// Resultado de abrir un botín o de recoger una entrada (docs/sistemas/12-botin.md, R9-R13).
enum class LootResult : std::uint8_t {
    LOOT_OK = 0,
    LOOT_NOT_FOUND = 1,
    LOOT_TOO_FAR = 2,
    LOOT_NO_RIGHTS = 3,
    LOOT_DEAD = 4,
    LOOT_NOT_OPEN = 5,
    LOOT_ALREADY_TAKEN = 6,
    LOOT_INV_FULL = 7,
    LOOT_FAILED = 8,
    LOOT_ROLLING = 9,
    LOOT_BAD_TARGET = 10,
};

// Estado de una entrada del botín (12-botin.md, R11). ROLLING: se está sorteando. ASSIGNED: ganada y pendiente de entregar; solo la ve su ganador.
enum class LootSlotState : std::uint8_t {
    LOOT_SLOT_AVAILABLE = 0,
    LOOT_SLOT_TAKING = 1,
    LOOT_SLOT_TAKEN = 2,
    LOOT_SLOT_ROLLING = 3,
    LOOT_SLOT_ASSIGNED = 4,
};

// Lo que elige cada uno en una tirada (12-botin.md, R21).
enum class LootRollChoice : std::uint8_t {
    LOOT_ROLL_PASS = 0,
    LOOT_ROLL_NEED = 1,
    LOOT_ROLL_GREED = 2,
};

// Resultado de aprender u olvidar una profesión, un rango o una receta (docs/sistemas/13-profesiones-y-fabricacion.md, R1-R7).
enum class ProfessionResult : std::uint8_t {
    PROF_OK = 0,
    PROF_UNKNOWN = 1,
    PROF_NOT_AVAILABLE = 2,
    PROF_TOO_MANY = 3,
    PROF_NO_TRAINER = 4,
    PROF_LEVEL_TOO_LOW = 5,
    PROF_SKILL_TOO_LOW = 6,
    PROF_NOT_ENOUGH_MONEY = 7,
    PROF_MAX_RANK = 8,
    PROF_NOT_LEARNED = 9,
    PROF_CANNOT_UNLEARN = 10,
    PROF_ALREADY_KNOWN = 11,
    PROF_NOT_CONFIRMED = 12,
    PROF_UNAVAILABLE = 13,
};

// Resultado de recolectar un nodo (13 R22-R25 y 12-botin.md R29-R31).
enum class GatherResult : std::uint8_t {
    GATHER_OK = 0,
    GATHER_NO_NODE = 1,
    GATHER_DEPLETED = 2,
    GATHER_TOO_FAR = 3,
    GATHER_NOT_LEARNED = 4,
    GATHER_SKILL_TOO_LOW = 5,
    GATHER_NO_TOOL = 6,
    GATHER_NO_VIGOR = 7,
    GATHER_INV_FULL = 8,
    GATHER_INTERRUPTED = 9,
    GATHER_BUSY = 10,
    GATHER_UNAVAILABLE = 11,
};

// Resultado de fabricar una unidad (13 R12-R19). CRAFT_FAILED = la tirada falló y se perdió la mitad de los materiales.
enum class CraftResult : std::uint8_t {
    CRAFT_OK = 0,
    CRAFT_FAILED = 1,
    CRAFT_UNKNOWN_RECIPE = 2,
    CRAFT_SKILL_TOO_LOW = 3,
    CRAFT_MISSING_REAGENTS = 4,
    CRAFT_NO_TOOL = 5,
    CRAFT_NO_STATION = 6,
    CRAFT_INV_FULL = 7,
    CRAFT_INTERRUPTED = 8,
    CRAFT_IN_COMBAT = 9,
    CRAFT_BUSY = 10,
    CRAFT_DEAD = 11,
    CRAFT_UNAVAILABLE = 12,
};

// Tipo de mensaje de chat (14-chat.md). WHISPER_INFORM solo lo envía el servidor: la copia que recibe quien susurra (R10).
enum class ChatMsgType : std::uint8_t {
    CHAT_MSG_SAY = 0,
    CHAT_MSG_YELL = 1,
    CHAT_MSG_EMOTE = 2,
    CHAT_MSG_WHISPER = 3,
    CHAT_MSG_WHISPER_INFORM = 4,
    CHAT_MSG_PARTY = 5,
    CHAT_MSG_GUILD = 6,
    CHAT_MSG_FACTION = 7,
    CHAT_MSG_CHANNEL = 8,
};

// Motivo de SMSG_CHAT_RESTRICTED (14-chat.md). NEW_CHARACTER e INVALID_LINK quedan reservados para cuando se implementen R27 y R23.
enum class ChatRestriction : std::uint8_t {
    CHAT_RESTRICTED_MUTED = 0,
    CHAT_RESTRICTED_THROTTLED = 1,
    CHAT_RESTRICTED_DUPLICATE = 2,
    CHAT_RESTRICTED_FILTERED = 3,
    CHAT_RESTRICTED_TOO_LONG = 4,
    CHAT_RESTRICTED_NEW_CHARACTER = 5,
    CHAT_RESTRICTED_NOT_IN_TRADE_AREA = 6,
    CHAT_RESTRICTED_READ_ONLY_CHANNEL = 7,
    CHAT_RESTRICTED_INVALID_LINK = 8,
    CHAT_RESTRICTED_NO_REPLY_TARGET = 9,
    CHAT_RESTRICTED_NOT_IN_GROUP = 10,
    CHAT_RESTRICTED_NOT_IN_GUILD = 11,
    CHAT_RESTRICTED_UNAVAILABLE = 12,
    CHAT_RESTRICTED_INVALID_TYPE = 13,
};

// Aviso de SMSG_CHANNEL_NOTIFY (R13).
enum class ChatChannelNotify : std::uint8_t {
    CHANNEL_JOINED = 0,
    CHANNEL_LEFT = 1,
    CHANNEL_ZONE_CHANGED = 2,
    CHANNEL_NOT_MEMBER = 3,
    CHANNEL_UNKNOWN = 4,
};

// Tipo de SMSG_SERVER_MESSAGE: texto amarillo del sistema, anuncio a todos, aviso de defensa de la zona o salida de un comando.
enum class ServerMessageKind : std::uint8_t {
    SERVER_MSG_INFO = 0,
    SERVER_MSG_ANNOUNCE = 1,
    SERVER_MSG_DEFENSE = 2,
    SERVER_MSG_COMMAND = 3,
};

// Orden a la que responde SMSG_SOCIAL_RESULT (docs/sistemas/15-social-grupos-y-hermandades.md).
enum class SocialCommand : std::uint8_t {
    SOCIAL_CMD_ADD_FRIEND = 0,
    SOCIAL_CMD_DEL_FRIEND = 1,
    SOCIAL_CMD_ADD_IGNORE = 2,
    SOCIAL_CMD_DEL_IGNORE = 3,
    SOCIAL_CMD_APPEAR_OFFLINE = 4,
    SOCIAL_CMD_GROUP_INVITE = 5,
    SOCIAL_CMD_GROUP_ACCEPT = 6,
    SOCIAL_CMD_GROUP_DECLINE = 7,
    SOCIAL_CMD_GROUP_UNINVITE = 8,
    SOCIAL_CMD_GROUP_LEAVE = 9,
    SOCIAL_CMD_GROUP_SET_LEADER = 10,
    SOCIAL_CMD_GROUP_SET_LOOT = 11,
    SOCIAL_CMD_GUILD_CREATE = 12,
    SOCIAL_CMD_GUILD_INVITE = 13,
    SOCIAL_CMD_GUILD_ACCEPT = 14,
    SOCIAL_CMD_GUILD_DECLINE = 15,
    SOCIAL_CMD_GUILD_ROSTER = 16,
    SOCIAL_CMD_GUILD_LEAVE = 17,
    SOCIAL_CMD_GUILD_REMOVE = 18,
    SOCIAL_CMD_GUILD_MOTD = 19,
    SOCIAL_CMD_GUILD_RANKS = 20,
    SOCIAL_CMD_GUILD_PROMOTE = 21,
    SOCIAL_CMD_GUILD_DEMOTE = 22,
    SOCIAL_CMD_GUILD_SET_LEADER = 23,
};

// Resultado de una orden social (docs/sistemas/15-social-grupos-y-hermandades.md). NOT_FOUND y NOT_AVAILABLE no distinguen 'no existe', 'desconectado', 'otra facción' ni 'te ignora' (R2, R13, R32).
enum class SocialResult : std::uint8_t {
    SOCIAL_OK = 0,
    SOCIAL_NOT_FOUND = 1,
    SOCIAL_SELF = 2,
    SOCIAL_LIST_FULL = 3,
    SOCIAL_ALREADY = 4,
    SOCIAL_NOT_IN_LIST = 5,
    SOCIAL_NOT_AVAILABLE = 6,
    SOCIAL_ALREADY_IN_GROUP = 7,
    SOCIAL_GROUP_FULL = 8,
    SOCIAL_NOT_LEADER = 9,
    SOCIAL_INVITE_PENDING = 10,
    SOCIAL_NO_INVITE = 11,
    SOCIAL_THROTTLED = 12,
    SOCIAL_NOT_IN_GROUP = 13,
    SOCIAL_NO_PERMISSION = 14,
    SOCIAL_ALREADY_IN_GUILD = 15,
    SOCIAL_GUILD_FULL = 16,
    SOCIAL_RANK_TOO_HIGH = 17,
    SOCIAL_NAME_INVALID = 18,
    SOCIAL_NAME_TAKEN = 19,
    SOCIAL_COOLDOWN = 20,
    SOCIAL_NOT_IN_GUILD = 21,
    SOCIAL_NOT_ENOUGH_MONEY = 22,
    SOCIAL_LEVEL_TOO_LOW = 23,
    SOCIAL_INVALID = 24,
    SOCIAL_IS_GUILD_MASTER = 25,
};

// Qué cambia en SMSG_FRIEND_STATUS (R5, R7).
enum class FriendStatus : std::uint8_t {
    FRIEND_ONLINE = 0,
    FRIEND_OFFLINE = 1,
    FRIEND_ADDED = 2,
    FRIEND_REMOVED = 3,
};

// Modo de botín del grupo (R20).
enum class LootMethod : std::uint8_t {
    LOOT_FREE = 0,
    LOOT_ROUND_ROBIN = 1,
    LOOT_MASTER = 2,
    LOOT_NEED_GREED = 3,
};

// Qué hace CMSG_GUILD_RANKS (R30, R31).
enum class GuildRankAction : std::uint8_t {
    GUILD_RANK_EDIT = 0,
    GUILD_RANK_ADD = 1,
    GUILD_RANK_DELETE = 2,
};

// Aviso a los miembros conectados en SMSG_GUILD_EVENT.
enum class GuildEvent : std::uint8_t {
    GUILD_EVENT_JOINED = 0,
    GUILD_EVENT_LEFT = 1,
    GUILD_EVENT_REMOVED = 2,
    GUILD_EVENT_PROMOTED = 3,
    GUILD_EVENT_DEMOTED = 4,
    GUILD_EVENT_LEADER = 5,
    GUILD_EVENT_MOTD = 6,
    GUILD_EVENT_RANKS = 7,
    GUILD_EVENT_ONLINE = 8,
    GUILD_EVENT_OFFLINE = 9,
};

// Signo sobre la cabeza de un PNJ para un personaje (16, R7).
enum class QuestGiverStatus : std::uint8_t {
    QUESTGIVER_NONE = 0,
    QUESTGIVER_AVAILABLE_LOW_LEVEL = 1,
    QUESTGIVER_INCOMPLETE = 2,
    QUESTGIVER_AVAILABLE = 3,
    QUESTGIVER_REWARD_READY = 4,
};

// Estado de una misión en el diario (16, character_quest.status).
enum class QuestState : std::uint8_t {
    QUEST_INCOMPLETE = 0,
    QUEST_COMPLETE = 1,
    QUEST_FAILED = 2,
};

// Respuesta del servidor a aceptar, entregar o abandonar una misión (16, R6-R27).
enum class QuestResult : std::uint8_t {
    QUEST_RESULT_ACCEPTED = 0,
    QUEST_RESULT_LOG_FULL = 1,
    QUEST_RESULT_NOT_ELIGIBLE = 2,
    QUEST_RESULT_TOO_FAR = 3,
    QUEST_RESULT_ALREADY_HAS = 4,
    QUEST_RESULT_ALREADY_DONE = 5,
    QUEST_RESULT_NOT_COMPLETE = 6,
    QUEST_RESULT_INVALID_CHOICE = 7,
    QUEST_RESULT_INVENTORY_FULL = 8,
    QUEST_RESULT_BRECHA_LIMIT = 9,
    QUEST_RESULT_UNKNOWN_QUEST = 10,
    QUEST_RESULT_ABANDONED = 11,
    QUEST_RESULT_FAILED = 12,
};

// Motivo de SMSG_QUESTUPDATE_FAILED (16, R19 y R31).
enum class QuestFailReason : std::uint8_t {
    QUEST_FAIL_TIMEOUT = 0,
    QUEST_FAIL_ESCORT_DIED = 1,
    QUEST_FAIL_DIED = 2,
    QUEST_FAIL_CYCLE_ENDED = 3,
};

// Tipo de objetivo de misión (16, quest_objective.type). En la v0.1: matar, recoger, explorar una región y hablar con un PNJ.
enum class QuestObjectiveType : std::uint8_t {
    OBJECTIVE_KILL = 0,
    OBJECTIVE_COLLECT = 1,
    OBJECTIVE_EXPLORE = 2,
    OBJECTIVE_TALK = 3,
};

// Resultado de CMSG_USE_HEARTHSTONE (17, R18-R20). seconds: canalización (CASTING) o reutilización restante (COOLDOWN).
enum class HearthstoneResult : std::uint8_t {
    HEARTH_CASTING = 0,
    HEARTH_INTERRUPTED = 1,
    HEARTH_COOLDOWN = 2,
    HEARTH_NOT_ALLOWED = 3,
    HEARTH_DONE = 4,
};

// Por qué el servidor recoloca al personaje en SMSG_TELEPORT.
enum class TeleportCause : std::uint8_t {
    TELEPORT_HEARTHSTONE = 0,
    TELEPORT_TAXI_ARRIVAL = 1,
    TELEPORT_SERVER = 2,
    TELEPORT_SHIP_CROSSING = 3,
    TELEPORT_SHIP_ARRIVAL = 4,
};

// Resultado de CMSG_SHIP_BOARD y de lo que pasa después con el pasaje (17, R26-R27). seconds: lo que falta para zarpar (SHIP_PASSAGE) o para llegar (SHIP_DEPARTED).
enum class ShipResult : std::uint8_t {
    SHIP_PASSAGE = 0,
    SHIP_DEPARTED = 1,
    SHIP_MISSED = 2,
    SHIP_NOT_A_CAPTAIN = 3,
    SHIP_TOO_FAR = 4,
    SHIP_UNKNOWN_ROUTE = 5,
    SHIP_NOT_ALLOWED = 6,
};

// Resultado de CMSG_ACTIVATE_TAXI (17, casas de postas). Ningún rechazo cobra.
enum class TaxiResult : std::uint8_t {
    TAXI_OK = 0,
    TAXI_TOO_FAR = 1,
    TAXI_NOT_A_MASTER = 2,
    TAXI_UNKNOWN_NODE = 3,
    TAXI_NO_ROUTE = 4,
    TAXI_NOT_ENOUGH_MONEY = 5,
    TAXI_NOT_ALLOWED = 6,
};

// Estado del ciclo de batalla (R3).
enum class BattleStatus : std::uint8_t {
    BATTLE_OPEN = 0,
    BATTLE_LOCKED = 1,
    BATTLE_RESOLVING = 2,
    BATTLE_PUBLISHED = 3,
};

// Lado elegido en una Brecha.
enum class BattleSide : std::uint8_t {
    BATTLE_SIDE_ATTACK = 0,
    BATTLE_SIDE_DEFENSE = 1,
};

// Modo del druida (R8); los demás envían BATTLE_MODE_NONE.
enum class BattleDruidMode : std::uint8_t {
    BATTLE_MODE_NONE = 0,
    BATTLE_MODE_ATTACK = 1,
    BATTLE_MODE_DEFENSE = 2,
};

// Estimación cualitativa del propio bando en una Brecha (R12).
enum class BattleEstimate : std::uint8_t {
    BATTLE_ESTIMATE_NONE = 0,
    BATTLE_ESTIMATE_FEW = 1,
    BATTLE_ESTIMATE_PLENTY = 2,
    BATTLE_ESTIMATE_MANY = 3,
};

// Resultado de CMSG_BATTLE_CHOOSE y CMSG_BATTLE_CANCEL_CHOICE.
enum class BattleChoiceResult : std::uint8_t {
    BATTLE_CHOICE_OK = 0,
    BATTLE_CHOICE_LOCKED = 1,
    BATTLE_CHOICE_LEVEL_TOO_LOW = 2,
    BATTLE_CHOICE_INVALID_BRECHA = 3,
    BATTLE_CHOICE_NOT_DISCOVERED = 4,
    BATTLE_CHOICE_INVALID_SUPPLY = 5,
    BATTLE_CHOICE_THROTTLED = 6,
    BATTLE_CHOICE_INVALID_MODE = 7,
    BATTLE_CHOICE_NO_CHOICE = 8,
    BATTLE_CHOICE_CANCELLED = 9,
};

// Motivo de un cambio de honor en SMSG_HONOR_UPDATE.
enum class HonorSource : std::uint8_t {
    HONOR_SOURCE_NONE = 0,
    HONOR_SOURCE_BATTLE = 1,
    HONOR_SOURCE_KILL = 2,
    HONOR_SOURCE_DISHONOR = 3,
    HONOR_SOURCE_OTHER = 4,
};

// Categoría de un ticket de ayuda (19-gm-y-moderacion.md R18). AUTO_REPORT solo lo usa el servidor.
enum class GmTicketCategory : std::uint8_t {
    TICKET_CAT_STUCK = 0,
    TICKET_CAT_BUG = 1,
    TICKET_CAT_HARASSMENT = 2,
    TICKET_CAT_CHEATING = 3,
    TICKET_CAT_ACCOUNT = 4,
    TICKET_CAT_CHILD_SAFETY = 5,
    TICKET_CAT_OTHER = 6,
    TICKET_CAT_AUTO_REPORT = 7,
};

// Respuesta a las peticiones de ticket del jugador (R18-R22).
enum class GmTicketResult : std::uint8_t {
    GMTICKET_OK = 0,
    GMTICKET_ALREADY_OPEN = 1,
    GMTICKET_DAILY_LIMIT = 2,
    GMTICKET_INVALID_TEXT = 3,
    GMTICKET_INVALID_CATEGORY = 4,
    GMTICKET_NOT_FOUND = 5,
};

// Estado de un ticket (R21).
enum class GmTicketStatus : std::uint8_t {
    TICKET_STATUS_OPEN = 0,
    TICKET_STATUS_ASSIGNED = 1,
    TICKET_STATUS_ANSWERED = 2,
    TICKET_STATUS_ESCALATED = 3,
    TICKET_STATUS_CLOSED = 4,
};

// Categoría de un reporte de jugador (fuera del chat; los del chat van por CMSG_CHAT_REPORT de 14).
enum class ReportCategory : std::uint8_t {
    REPORT_CAT_OFFENSIVE_NAME = 0,
    REPORT_CAT_CHEATING = 1,
    REPORT_CAT_HARASSMENT = 2,
    REPORT_CAT_BOT = 3,
    REPORT_CAT_CHILD_SAFETY = 4,
    REPORT_CAT_OTHER = 5,
};

// Respuesta a CMSG_REPORT_PLAYER.
enum class ReportResult : std::uint8_t {
    REPORT_RECEIVED = 0,
    REPORT_INVALID_TARGET = 1,
    REPORT_ALREADY_REPORTED = 2,
    REPORT_THROTTLED = 3,
    REPORT_INVALID_CATEGORY = 4,
};

// Resultado de un comando de GM (SMSG_GM_COMMAND_RESULT). Un comando sin permiso responde UNKNOWN, igual que uno que no existe (R4).
enum class GmCommandResult : std::uint8_t {
    GM_COMMAND_OK = 0,
    GM_COMMAND_UNKNOWN = 1,
    GM_COMMAND_FAILED = 2,
};

// Tipo de SMSG_GM_MESSAGE: anuncio a todo el reino, aviso al jugador, alerta para el equipo, aviso de teletransporte o de que un GM respondió.
enum class GmMessageKind : std::uint8_t {
    GM_MESSAGE_ANNOUNCEMENT = 0,
    GM_MESSAGE_WARNING = 1,
    GM_MESSAGE_STAFF_ALERT = 2,
    GM_MESSAGE_INFO = 3,
};

// Tipo de sanción (SMSG_SANCTION_NOTICE).
enum class SanctionKindWire : std::uint8_t {
    SANCTION_WARNING = 0,
    SANCTION_MUTE = 1,
    SANCTION_SUSPENSION = 2,
    SANCTION_BAN = 3,
    SANCTION_KICK = 4,
};

// Resultado de CMSG_SET_TITLE (20-progresion-extra.md, R11).
enum class TitleResult : std::uint8_t {
    TITLE_OK = 0,
    TITLE_NOT_OWNED = 1,
    TITLE_RATE_LIMITED = 2,
};

// Clasificaciones de la temporada (20-progresion-extra.md, R16).
enum class LeaderboardBoard : std::uint8_t {
    BOARD_SEASON_HONOR = 0,
    BOARD_BATTLES_WON = 1,
    BOARD_ACHIEVEMENT_POINTS = 2,
    BOARD_REGIONS_DISCOVERED = 3,
};

// Resultado de CMSG_LEADERBOARD_QUERY.
enum class LeaderboardResult : std::uint8_t {
    LEADERBOARD_OK = 0,
    LEADERBOARD_UNKNOWN_BOARD = 1,
    LEADERBOARD_BAD_PAGE = 2,
    LEADERBOARD_RATE_LIMITED = 3,
    LEADERBOARD_NO_SEASON = 4,
};

// Estadísticas por personaje que cuenta el servidor (SMSG_STATISTICS).
enum class StatisticId : std::uint8_t {
    STAT_CREATURES_KILLED = 0,
    STAT_DEATHS = 1,
    STAT_QUESTS_COMPLETED = 2,
    STAT_REGIONS_DISCOVERED = 3,
    STAT_ITEMS_CRAFTED = 4,
    STAT_RESOURCES_GATHERED = 5,
    STAT_BATTLES_PARTICIPATED = 6,
    STAT_BATTLES_WON = 7,
    STAT_BRECHAS_FLIPPED = 8,
    STAT_HONORABLE_KILLS = 9,
    STAT_ACHIEVEMENT_POINTS = 10,
    STAT_HONOR_EARNED = 11,
};

// Por qué no se puede entrar en una mazmorra.
enum class DungeonResult : std::uint8_t {
    DUNGEON_OK = 0,
    DUNGEON_TOO_FAR = 1,
    DUNGEON_LEVEL_TOO_LOW = 2,
    DUNGEON_FULL = 3,
    DUNGEON_IN_COMBAT = 4,
    DUNGEON_DEAD = 5,
    DUNGEON_TOO_MANY = 6,
    DUNGEON_NOT_AVAILABLE = 7,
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
    SMSG_OBJECT_CREATE = 0x0060,  // worldserver · guid:u64, type:ObjectType, template_id:u32, name:string, level:u8, faction:u8, race_id:u8, class_id:u8, body_type:u8, skin_tone:u8, head:u8, hair_style:u8, hair_color:u8, beard:u8, x:f32, y:f32, facing:u8, speed:f32, is_ghost:u8
    SMSG_OBJECT_DESTROY = 0x0061,  // worldserver · guid:u64
    SMSG_MOVE_UPDATE = 0x0062,  // worldserver · guid:u64, x:f32, y:f32, facing:u8, moving:u8, server_tick:u32
    CMSG_MOVE_INPUT = 0x0070,  // worldserver · sequence:u32, direction:u8, flags:u8
    SMSG_MOVE_ACK = 0x0071,  // worldserver · sequence:u32, x:f32, y:f32, speed:f32
    SMSG_UNIT_STATS = 0x0300,  // worldserver · power_type:u8, secondary_power_type:u8, stats:[base:u32, total:u32], max_health:u32, max_power:u32, armor:u32, attack_power:u32, ranged_attack_power:u32, spell_power:u32, crit_melee:f32, crit_ranged:f32, crit_spell:f32, dodge:f32, parry:f32, block:f32, block_value:u32, haste:f32, hit_melee:f32, hit_spell:f32, mana_per_5:u32, resistances:[value:i32]
    SMSG_UNIT_HEALTH = 0x0301,  // worldserver · guid:u64, health:u32, max_health:u32, power_type:u8, power:u32, max_power:u32, secondary_power:u8
    CMSG_REQUEST_STATS = 0x0302,  // worldserver · sin campos
    CMSG_STAND_STATE_CHANGE = 0x0303,  // worldserver · state:StandState
    SMSG_STAND_STATE_UPDATE = 0x0304,  // worldserver · guid:u64, state:StandState
    SMSG_XP_STATE = 0x0400,  // worldserver · level:u8, max_level:u8, xp:u32, xp_to_next:u32, rest_xp:u32, rest_state:RestState
    SMSG_XP_GAINED = 0x0401,  // worldserver · amount:u32, source:XpGainSource, source_ref:u64, rest_bonus:u32, racial_bonus:u32, group_bonus:u32, xp:u32, rest_xp:u32
    SMSG_LEVELUP_INFO = 0x0402,  // worldserver · new_level:u8, health_delta:i32, power_delta:i32, stat_deltas:[delta:i32], new_spells_available:u8, talent_points:u8
    SMSG_LEVELUP_VISUAL = 0x0403,  // worldserver · guid:u64, new_level:u8
    CMSG_SET_SELECTION = 0x0500,  // worldserver · target_guid:u64
    CMSG_ATTACK_START = 0x0501,  // worldserver · target_guid:u64, ranged:u8
    CMSG_ATTACK_STOP = 0x0502,  // worldserver · sin campos
    SMSG_ATTACK_START = 0x0503,  // worldserver · attacker_guid:u64, victim_guid:u64
    SMSG_ATTACK_STOP = 0x0504,  // worldserver · attacker_guid:u64, victim_guid:u64
    SMSG_DAMAGE_LOG = 0x0505,  // worldserver · attacker_guid:u64, victim_guid:u64, spell_id:u32, amount:u32, school:u8, hit_result:AttackHitResult, critical:u8, blocked:u32, overkill:u32
    SMSG_ATTACK_SWING_ERROR = 0x0506,  // worldserver · reason:AttackSwingError
    SMSG_COMBAT_STATE = 0x0507,  // worldserver · in_combat:u8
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
    SMSG_PLAYER_DIED = 0x0700,  // worldserver · killer_guid:u64, killer_type:KillerType, durability_lost_pct:u8, auto_release_in_ms:u32
    SMSG_UNIT_DIED = 0x0701,  // worldserver · guid:u64, killer_guid:u64
    CMSG_REPOP_REQUEST = 0x0702,  // worldserver · sin campos
    SMSG_DEATH_RELEASE_LOC = 0x0703,  // worldserver · map_id:u32, x:f32, y:f32
    SMSG_CORPSE_LOCATION = 0x0704,  // worldserver · map_id:u32, x:f32, y:f32, reclaim_in_ms:u32
    CMSG_RECLAIM_CORPSE = 0x0705,  // worldserver · sin campos
    CMSG_SPIRIT_HEALER_ACTIVATE = 0x0706,  // worldserver · npc_guid:u64
    SMSG_RESURRECT_REQUEST = 0x0707,  // worldserver · caster_guid:u64, caster_name:string, spell_id:u32, expires_in_ms:u32
    CMSG_RESURRECT_RESPONSE = 0x0708,  // worldserver · caster_guid:u64, accept:u8
    SMSG_RESURRECTED = 0x0709,  // worldserver · map_id:u32, x:f32, y:f32, health:u32, power:u32, source:ResurrectSource
    SMSG_DEATH_ACTION_FAILED = 0x070A,  // worldserver · error:DeathActionError, wait_ms:u32
    CMSG_CREATURE_QUERY = 0x0800,  // worldserver · entry:u32
    SMSG_CREATURE_QUERY_RESPONSE = 0x0801,  // worldserver · entry:u32, found:u8, name:string, subname:string, creature_type:u8, family:string, rank:u8, sprite_key:string, combat_radius:f32, npc_flags:u32, disposition:CreatureDisposition
    SMSG_AI_REACTION = 0x0802,  // worldserver · guid:u64, reaction:AiReaction
    CMSG_GOSSIP_HELLO = 0x0810,  // worldserver · npc_guid:u64
    SMSG_GOSSIP_MENU = 0x0811,  // worldserver · npc_guid:u64, text_key:string, options:[index:u8, action:GossipAction, text_key:string]
    CMSG_GOSSIP_SELECT_OPTION = 0x0812,  // worldserver · npc_guid:u64, option_index:u8
    SMSG_GOSSIP_CLOSE = 0x0813,  // worldserver · npc_guid:u64
    SMSG_GOSSIP_FAILED = 0x0814,  // worldserver · npc_guid:u64, reason:GossipFailure
    SMSG_GROUND_ZONE = 0x0815,  // worldserver · zone_id:u32, caster_guid:u64, spell_id:u32, shape:GroundShape, style:GroundStyle, x:f32, y:f32, size_a:f32, size_b:f32, angle:f32, warn_ms:u32, active_ms:u32, tiles:[x:i32, y:i32]
    SMSG_GROUND_ZONE_REMOVED = 0x0816,  // worldserver · zone_id:u32
    SMSG_ENCOUNTER = 0x0817,  // worldserver · boss_guid:u64, template_id:u32, state:EncounterState, phase:u8, elapsed_ms:u32
    CMSG_ITEM_QUERY = 0x0900,  // worldserver · entry:u32
    SMSG_ITEM_QUERY_RESPONSE = 0x0901,  // worldserver · entry:u32, found:u8, name:string, description:string, quality:u8, item_class:u8, item_subclass:u8, inventory_type:u8, item_level:u16, required_level:u8, allowed_classes:u32, allowed_races:u32, bonding:u8, max_stack:u32, max_count:u16, unique_equipped:u8, bag_slots:u8, buy_price:u32, sell_price:u32, armor:u32, block:u32, damage_min:u32, damage_max:u32, weapon_speed_ms:u32, max_durability:u32, stats:[type:u8, value:i32], icon_key:string, display_id:u32, flags:u32
    SMSG_ITEM_INSTANCE_DATA = 0x0902,  // worldserver · item_guid:u64, entry:u32, count:u32, durability:u32, max_durability:u32, bound:u8, charges:u16, creator_guid:u64
    SMSG_DURABILITY_UPDATE = 0x0903,  // worldserver · items:[item_guid:u64, durability:u32, max_durability:u32]
    CMSG_USE_ITEM = 0x0904,  // worldserver · request_id:u32, container:u8, slot:u8, item_guid:u64, target_guid:u64, confirm_bind:u8
    SMSG_USE_ITEM_RESULT = 0x0905,  // worldserver · request_id:u32, result:UseItemResult, reason:SpellFailReason
    SMSG_INVENTORY_FULL = 0x0A00,  // worldserver · containers:[container:u8, size:u8], slots:[container:u8, slot:u8, item_guid:u64, item_id:u32, count:u32]
    SMSG_INVENTORY_UPDATE = 0x0A01,  // worldserver · request_id:u32, containers:[container:u8, size:u8], slots:[container:u8, slot:u8, item_guid:u64, item_id:u32, count:u32]
    SMSG_INVENTORY_ERROR = 0x0A02,  // worldserver · request_id:u32, error:InventoryError
    CMSG_SWAP_ITEM = 0x0A10,  // worldserver · request_id:u32, src_container:u8, src_slot:u8, src_item_guid:u64, dst_container:u8, dst_slot:u8, dst_item_guid:u64
    CMSG_SPLIT_ITEM = 0x0A11,  // worldserver · request_id:u32, src_container:u8, src_slot:u8, src_item_guid:u64, dst_container:u8, dst_slot:u8, count:u32
    CMSG_EQUIP_ITEM = 0x0A12,  // worldserver · request_id:u32, src_container:u8, src_slot:u8, src_item_guid:u64
    CMSG_AUTOSTORE_ITEM = 0x0A13,  // worldserver · request_id:u32, src_container:u8, src_slot:u8, src_item_guid:u64
    CMSG_DESTROY_ITEM = 0x0A14,  // worldserver · request_id:u32, container:u8, slot:u8, item_guid:u64, count:u32, confirm:u8
    CMSG_LIST_INVENTORY = 0x0B01,  // worldserver · vendor_guid:u64
    SMSG_LIST_INVENTORY = 0x0B02,  // worldserver · vendor_guid:u64, can_repair:u8, items:[item_entry:u32, price:u32, stock:i32, batch:u32]
    CMSG_BUY_ITEM = 0x0B03,  // worldserver · request_id:u32, vendor_guid:u64, item_entry:u32, count:u32, expected_total:u64
    CMSG_SELL_ITEM = 0x0B04,  // worldserver · request_id:u32, vendor_guid:u64, item_entry:u32, count:u32
    CMSG_BUYBACK_ITEM = 0x0B05,  // worldserver · request_id:u32, vendor_guid:u64, buyback_slot:u8
    CMSG_REPAIR_ITEM = 0x0B06,  // worldserver · request_id:u32, vendor_guid:u64, item_guid:u64
    SMSG_VENDOR_RESULT = 0x0B07,  // worldserver · request_id:u32, action:VendorAction, result:VendorResult, item_entry:u32, count:u32, money:u64
    SMSG_BUYBACK_LIST = 0x0B08,  // worldserver · items:[buyback_slot:u8, item_entry:u32, count:u32, price:u32]
    SMSG_MONEY_UPDATE = 0x0B09,  // worldserver · money:u64, delta:u64, delta_negative:u8, reason:MoneyReasonCode
    CMSG_INITIATE_TRADE = 0x0B20,  // worldserver · target_guid:u64
    CMSG_BEGIN_TRADE = 0x0B21,  // worldserver · trade_id:u64
    CMSG_SET_TRADE_ITEM = 0x0B22,  // worldserver · trade_id:u64, trade_slot:u8, item_entry:u32, count:u32
    CMSG_CLEAR_TRADE_ITEM = 0x0B23,  // worldserver · trade_id:u64, trade_slot:u8
    CMSG_SET_TRADE_MONEY = 0x0B24,  // worldserver · trade_id:u64, amount:u64
    CMSG_ACCEPT_TRADE = 0x0B25,  // worldserver · trade_id:u64, revision:u32
    CMSG_UNACCEPT_TRADE = 0x0B26,  // worldserver · trade_id:u64
    CMSG_CANCEL_TRADE = 0x0B27,  // worldserver · trade_id:u64
    SMSG_TRADE_STATUS = 0x0B28,  // worldserver · trade_id:u64, status:TradeStatus, reason:TradeReason, other_guid:u64
    SMSG_TRADE_UPDATE = 0x0B29,  // worldserver · trade_id:u64, revision:u32, accept_unlock_in_ms:u32, my_money:u64, my_accepted:u8, my_items:[trade_slot:u8, item_entry:u32, count:u32], their_money:u64, their_accepted:u8, their_items:[trade_slot:u8, item_entry:u32, count:u32]
    CMSG_GET_MAIL_LIST = 0x0B40,  // worldserver · mailbox_guid:u64
    SMSG_MAIL_LIST = 0x0B41,  // worldserver · mails:[mail_id:u64, type:MailType, sender_guid:u64, subject:string, body:string, money:u64, expires_in_s:u32, read:u8], attachments:[mail_id:u64, attachment_id:u64, item_entry:u32, count:u32]
    CMSG_MAIL_TAKE_ITEM = 0x0B42,  // worldserver · request_id:u32, mailbox_guid:u64, mail_id:u64, attachment_id:u64
    CMSG_MAIL_TAKE_MONEY = 0x0B43,  // worldserver · request_id:u32, mailbox_guid:u64, mail_id:u64
    CMSG_MAIL_DELETE = 0x0B44,  // worldserver · request_id:u32, mailbox_guid:u64, mail_id:u64
    SMSG_MAIL_RESULT = 0x0B45,  // worldserver · request_id:u32, action:MailAction, result:MailResult, mail_id:u64
    SMSG_NEW_MAIL = 0x0B46,  // worldserver · unread:u32
    CMSG_LOOT = 0x0C00,  // worldserver · target_guid:u64
    SMSG_LOOT_RESPONSE = 0x0C01,  // worldserver · target_guid:u64, loot_id:u32, result:LootResult, money:u32, items:[loot_slot:u8, entry:u32, count:u32, state:LootSlotState]
    CMSG_AUTOSTORE_LOOT_ITEM = 0x0C02,  // worldserver · request_id:u32, loot_id:u32, loot_slot:u8
    CMSG_LOOT_MONEY = 0x0C03,  // worldserver · request_id:u32, loot_id:u32
    CMSG_LOOT_RELEASE = 0x0C04,  // worldserver · loot_id:u32
    SMSG_LOOT_REMOVED = 0x0C05,  // worldserver · loot_id:u32, loot_slot:u8
    SMSG_LOOT_RELEASE = 0x0C06,  // worldserver · loot_id:u32
    SMSG_LOOT_MONEY_CLEARED = 0x0C07,  // worldserver · loot_id:u32
    SMSG_LOOT_MONEY_NOTIFY = 0x0C08,  // worldserver · amount:u32, shared:u8
    SMSG_LOOT_ACTION_FAILED = 0x0C09,  // worldserver · request_id:u32, loot_id:u32, loot_slot:u8, result:LootResult
    CMSG_AUTOLOOT_ALL = 0x0C0A,  // worldserver · loot_id:u32
    SMSG_LOOT_AVAILABLE = 0x0C0B,  // worldserver · target_guid:u64, lootable:u8
    SMSG_LOOT_PENDING = 0x0C0C,  // worldserver · items:u32, money:u32
    SMSG_LOOT_START_ROLL = 0x0C0D,  // worldserver · roll_id:u32, loot_id:u32, loot_slot:u8, entry:u32, count:u32, timeout_ms:u32, can_need:u8
    CMSG_LOOT_ROLL = 0x0C0E,  // worldserver · roll_id:u32, choice:LootRollChoice
    SMSG_LOOT_ROLL = 0x0C0F,  // worldserver · roll_id:u32, player_guid:u64, choice:LootRollChoice, number:u8
    SMSG_LOOT_ROLL_WON = 0x0C10,  // worldserver · roll_id:u32, winner_guid:u64, choice:LootRollChoice, number:u8, by_mail:u8
    SMSG_LOOT_ALL_PASSED = 0x0C11,  // worldserver · roll_id:u32
    CMSG_LOOT_MASTER_GIVE = 0x0C12,  // worldserver · request_id:u32, loot_id:u32, loot_slot:u8, target_guid:u64
    SMSG_LOOT_MASTER_LIST = 0x0C13,  // worldserver · loot_id:u32, threshold:u8, candidates:[guid:u64]
    CMSG_LEARN_PROFESSION = 0x0D01,  // worldserver · trainer_guid:u64, profession_id:u32
    SMSG_LEARN_PROFESSION_RESULT = 0x0D02,  // worldserver · result:ProfessionResult, profession_id:u32, rank:u8, recipes:[recipe_id:u32]
    CMSG_UNLEARN_PROFESSION = 0x0D03,  // worldserver · profession_id:u32, confirm:u8
    CMSG_LEARN_RECIPE = 0x0D04,  // worldserver · trainer_guid:u64, recipe_id:u32
    SMSG_LEARN_RECIPE_RESULT = 0x0D05,  // worldserver · result:ProfessionResult, recipe_id:u32
    SMSG_PROFESSIONS = 0x0D06,  // worldserver · vigor:u16, max_vigor:u16, professions:[profession_id:u32, skill:u16, max_skill:u16, rank:u8], recipes:[recipe_id:u32]
    SMSG_SKILL_UPDATE = 0x0D07,  // worldserver · profession_id:u32, skill:u16, max_skill:u16, rank:u8
    CMSG_GATHER = 0x0D10,  // worldserver · node_guid:u64
    SMSG_GATHER_START = 0x0D11,  // worldserver · node_guid:u64, cast_ms:u32
    SMSG_GATHER_RESULT = 0x0D12,  // worldserver · result:GatherResult, node_guid:u64, items:[item_id:u32, count:u32], vigor:u16
    CMSG_CRAFT = 0x0D20,  // worldserver · recipe_id:u32, count:u8
    SMSG_CRAFT_START = 0x0D21,  // worldserver · recipe_id:u32, cast_ms:u32, remaining:u8
    SMSG_CRAFT_RESULT = 0x0D22,  // worldserver · result:CraftResult, recipe_id:u32, item_id:u32, count:u32, skill_after:u16
    CMSG_CRAFT_CANCEL = 0x0D23,  // worldserver · sin campos
    CMSG_MESSAGECHAT = 0x0E00,  // worldserver · chat_type:ChatMsgType, target_name:string, channel_id:u32, text:string
    SMSG_MESSAGECHAT = 0x0E01,  // worldserver · message_id:u64, chat_type:ChatMsgType, channel_id:u32, sender_guid:u64, sender_name:string, sender_flags:u8, language_garbled:u8, text:string
    SMSG_CHAT_PLAYER_NOT_AVAILABLE = 0x0E02,  // worldserver · target_name:string
    CMSG_JOIN_CHANNEL = 0x0E03,  // worldserver · channel_id:u32
    CMSG_LEAVE_CHANNEL = 0x0E04,  // worldserver · channel_id:u32
    SMSG_CHANNEL_NOTIFY = 0x0E05,  // worldserver · notify:ChatChannelNotify, channel_id:u32, zone_id:u32
    SMSG_CHAT_RESTRICTED = 0x0E06,  // worldserver · reason:ChatRestriction, seconds_left:u32
    SMSG_SERVER_MESSAGE = 0x0E07,  // worldserver · kind:ServerMessageKind, text:string
    SMSG_FRIEND_LIST = 0x0F01,  // worldserver · friends:[guid:u64, name:string, mutual:u8, online:u8, level:u8, class_id:u8, zone_id:u32, note:string], ignores:[guid:u64, name:string]
    CMSG_ADD_FRIEND = 0x0F02,  // worldserver · name:string, note:string
    CMSG_DEL_FRIEND = 0x0F03,  // worldserver · guid:u64
    SMSG_FRIEND_STATUS = 0x0F04,  // worldserver · status:FriendStatus, guid:u64, name:string, mutual:u8, online:u8, level:u8, class_id:u8, zone_id:u32
    CMSG_ADD_IGNORE = 0x0F05,  // worldserver · name:string
    CMSG_DEL_IGNORE = 0x0F06,  // worldserver · guid:u64
    CMSG_SET_APPEAR_OFFLINE = 0x0F07,  // worldserver · enabled:u8
    SMSG_APPEAR_OFFLINE = 0x0F08,  // worldserver · enabled:u8
    CMSG_GROUP_INVITE = 0x0F10,  // worldserver · name:string
    SMSG_GROUP_INVITE = 0x0F11,  // worldserver · inviter_name:string, expires_in_s:u16
    CMSG_GROUP_ACCEPT = 0x0F12,  // worldserver · sin campos
    CMSG_GROUP_DECLINE = 0x0F13,  // worldserver · sin campos
    CMSG_GROUP_UNINVITE = 0x0F14,  // worldserver · guid:u64
    CMSG_GROUP_LEAVE = 0x0F15,  // worldserver · sin campos
    CMSG_GROUP_SET_LEADER = 0x0F16,  // worldserver · guid:u64
    CMSG_GROUP_SET_LOOT = 0x0F17,  // worldserver · method:LootMethod, threshold:u8, master_guid:u64
    SMSG_GROUP_LIST = 0x0F18,  // worldserver · group_id:u32, leader_guid:u64, loot_method:LootMethod, loot_threshold:u8, master_guid:u64, members:[guid:u64, name:string, online:u8, level:u8, class_id:u8]
    CMSG_GUILD_CREATE = 0x0F20,  // worldserver · name:string
    CMSG_GUILD_INVITE = 0x0F21,  // worldserver · name:string
    SMSG_GUILD_INVITE = 0x0F22,  // worldserver · inviter_name:string, guild_name:string, expires_in_s:u16
    CMSG_GUILD_ACCEPT = 0x0F23,  // worldserver · sin campos
    CMSG_GUILD_DECLINE = 0x0F24,  // worldserver · sin campos
    CMSG_GUILD_ROSTER = 0x0F25,  // worldserver · sin campos
    SMSG_GUILD_ROSTER = 0x0F26,  // worldserver · guild_id:u32, name:string, motd:string, ranks:[rank_id:u8, name:string, rights:u32], members:[guid:u64, name:string, rank_id:u8, level:u8, class_id:u8, online:u8, zone_id:u32, days_offline:u16]
    CMSG_GUILD_LEAVE = 0x0F27,  // worldserver · sin campos
    CMSG_GUILD_REMOVE = 0x0F28,  // worldserver · guid:u64
    CMSG_GUILD_MOTD = 0x0F29,  // worldserver · text:string
    CMSG_GUILD_RANKS = 0x0F2A,  // worldserver · action:GuildRankAction, rank_id:u8, name:string, rights:u32
    CMSG_GUILD_PROMOTE = 0x0F2B,  // worldserver · guid:u64
    CMSG_GUILD_DEMOTE = 0x0F2C,  // worldserver · guid:u64
    CMSG_GUILD_SET_LEADER = 0x0F2D,  // worldserver · guid:u64
    SMSG_GUILD_EVENT = 0x0F2E,  // worldserver · event:GuildEvent, name:string, target_name:string, rank_id:u8
    SMSG_SOCIAL_RESULT = 0x0F30,  // worldserver · command:SocialCommand, result:SocialResult, name:string
    CMSG_QUESTGIVER_STATUS_QUERY = 0x1001,  // worldserver · npc_guid:u64
    SMSG_QUESTGIVER_STATUS = 0x1002,  // worldserver · npc_guid:u64, status:QuestGiverStatus
    CMSG_QUESTGIVER_HELLO = 0x1003,  // worldserver · npc_guid:u64
    SMSG_QUESTGIVER_QUEST_LIST = 0x1004,  // worldserver · npc_guid:u64, greeting:string, quests:[quest_id:u32, title:string, status:QuestGiverStatus]
    CMSG_QUESTGIVER_QUERY_QUEST = 0x1005,  // worldserver · npc_guid:u64, quest_id:u32
    SMSG_QUEST_DETAILS = 0x1006,  // worldserver · npc_guid:u64, quest_id:u32, quest_level:u8, title:string, details:string, objectives_text:string, objectives:[type:QuestObjectiveType, target:u32, count:u16, text:string], reward_xp:u32, reward_money:u32, reward_items:[choice:u8, item_id:u32, count:u32], reward_reputation:[faction_id:u32, value:i32]
    CMSG_QUESTGIVER_ACCEPT_QUEST = 0x1007,  // worldserver · npc_guid:u64, quest_id:u32
    SMSG_QUEST_RESULT = 0x1008,  // worldserver · quest_id:u32, result:QuestResult, slot:u8
    SMSG_QUESTUPDATE_PROGRESS = 0x1009,  // worldserver · quest_id:u32, index:u8, current:u16, required:u16
    SMSG_QUESTUPDATE_COMPLETE = 0x100A,  // worldserver · quest_id:u32
    SMSG_QUESTUPDATE_FAILED = 0x100B,  // worldserver · quest_id:u32, reason:QuestFailReason
    CMSG_QUESTGIVER_COMPLETE_QUEST = 0x100C,  // worldserver · npc_guid:u64, quest_id:u32
    SMSG_QUESTGIVER_OFFER_REWARD = 0x100D,  // worldserver · npc_guid:u64, quest_id:u32, completion_text:string, reward_xp:u32, reward_money:u32, reward_items:[choice:u8, item_id:u32, count:u32], reward_reputation:[faction_id:u32, value:i32]
    CMSG_QUESTGIVER_CHOOSE_REWARD = 0x100E,  // worldserver · npc_guid:u64, quest_id:u32, choice_index:u8
    SMSG_QUEST_REWARD = 0x100F,  // worldserver · quest_id:u32, xp:u32, money:u32, items:[item_id:u32, count:u32], next_quest_id:u32
    CMSG_QUESTLOG_REMOVE_QUEST = 0x1010,  // worldserver · slot:u8
    SMSG_QUEST_LOG = 0x1011,  // worldserver · max_entries:u8, entries:[slot:u8, quest_id:u32, title:string, state:QuestState, seconds_left:u32, progress0:u16, progress1:u16, progress2:u16, progress3:u16]
    SMSG_REPUTATION_LIST = 0x1020,  // worldserver · watched_faction_id:u32, factions:[faction_id:u32, standing:i32, flags:u8]
    SMSG_REPUTATION_UPDATE = 0x1021,  // worldserver · faction_id:u32, standing:i32, delta:i32
    CMSG_SET_WATCHED_FACTION = 0x1022,  // worldserver · faction_id:u32
    SMSG_QUEST_AREAS = 0x1023,  // worldserver · quest_id:u32, areas:[objective:u8, map_id:u32, x:f32, y:f32, radius:f32]
    SMSG_ZONE_CHANGED = 0x1101,  // worldserver · zone_id:u32, name:string, min_level:u8, max_level:u8, owner:u8, sanctuary:u8, rest_area:u8, pvp:u8
    SMSG_EXPLORATION = 0x1102,  // worldserver · region_id:u32, zone_id:u32, name:string
    CMSG_BINDER_ACTIVATE = 0x1103,  // worldserver · npc_guid:u64
    SMSG_BIND_POINT = 0x1104,  // worldserver · zone_id:u32, name:string, map_id:u32, x:f32, y:f32
    CMSG_USE_HEARTHSTONE = 0x1105,  // worldserver · sin campos
    SMSG_HEARTHSTONE_RESULT = 0x1106,  // worldserver · result:HearthstoneResult, seconds:u32
    SMSG_TELEPORT = 0x1107,  // worldserver · map_id:u32, x:f32, y:f32, facing:u8, cause:TeleportCause
    CMSG_TAXI_NODES = 0x1108,  // worldserver · npc_guid:u64
    SMSG_TAXI_NODES = 0x1109,  // worldserver · current_node:u32, destinations:[node_id:u32, name:string, price:u32, duration_s:u32]
    CMSG_ACTIVATE_TAXI = 0x110A,  // worldserver · npc_guid:u64, dest_node:u32
    SMSG_TAXI_RESULT = 0x110B,  // worldserver · result:TaxiResult, dest_node:u32, duration_s:u32
    SMSG_TAXI_NODE_DISCOVERED = 0x110C,  // worldserver · node_id:u32, name:string
    SMSG_MAP_PLACES = 0x110D,  // worldserver · more:u8, places:[poi_id:u32, kind:u8, zone_id:u32, name:string, x:f32, y:f32]
    CMSG_SHIP_ROUTES = 0x110E,  // worldserver · npc_guid:u64
    SMSG_SHIP_ROUTES = 0x110F,  // worldserver · routes:[route_id:u32, name:string, zone:string, min_level:u8, max_level:u8, departs_in_s:u32, duration_s:u32]
    CMSG_SHIP_BOARD = 0x1110,  // worldserver · npc_guid:u64, route_id:u32
    SMSG_SHIP_RESULT = 0x1111,  // worldserver · result:ShipResult, route_id:u32, seconds:u32
    CMSG_BATTLE_STATE_QUERY = 0x1201,  // worldserver · sin campos
    SMSG_BATTLE_STATE = 0x1202,  // worldserver · battle_id:u32, status:BattleStatus, bell_at_utc:u64, seconds_left:u32, brechas:[brecha_id:u32, region_id:u32, owner:u8, category_id:u16, in_grace:u8, can_attack:u8, can_defend:u8, own_estimate:BattleEstimate], choice_brecha_id:u32, choice_side:BattleSide, choice_mode:BattleDruidMode, choice_supplies:[item_id:u32]
    CMSG_BATTLE_CHOOSE = 0x1203,  // worldserver · brecha_id:u32, side:BattleSide, druid_mode:BattleDruidMode, supplies:[item_id:u32]
    CMSG_BATTLE_CANCEL_CHOICE = 0x1204,  // worldserver · sin campos
    SMSG_BATTLE_CHOICE_RESULT = 0x1205,  // worldserver · result:BattleChoiceResult, battle_id:u32, brecha_id:u32, side:BattleSide, druid_mode:BattleDruidMode
    SMSG_BATTLE_RESULT = 0x1206,  // worldserver · battle_id:u32, brechas:[brecha_id:u32, old_owner:u8, new_owner:u8, attackers:BattleEstimate, defenders:BattleEstimate], participated:u8, brecha_id:u32, won:u8, fallen:u8, xp:u32, honor:u32, items:u8
    CMSG_BATTLE_CHRONICLE = 0x1207,  // worldserver · battle_id:u32
    SMSG_BATTLE_CHRONICLE = 0x1208,  // worldserver · battle_id:u32, found:u8, text:string
    SMSG_HONOR_UPDATE = 0x1209,  // worldserver · honor_total:u32, honor_season:u32, honorable_kills_total:u32, honorable_kills_today:u32, delta:i32, source:HonorSource, victim_name:string, dr_percent:u8
    SMSG_BATTLE_BELL_WARNING = 0x120A,  // worldserver · minutes_left:u8
    CMSG_SET_CHRONICLE_OPT_IN = 0x120B,  // worldserver · enabled:u8
    SMSG_CHRONICLE_OPT_IN = 0x120C,  // worldserver · enabled:u8
    CMSG_GMTICKET_CREATE = 0x1300,  // worldserver · category:GmTicketCategory, text:string
    SMSG_GMTICKET_RESULT = 0x1301,  // worldserver · result:GmTicketResult, ticket_id:u32
    CMSG_GMTICKET_UPDATE_TEXT = 0x1302,  // worldserver · text:string
    CMSG_GMTICKET_DELETE = 0x1303,  // worldserver · sin campos
    CMSG_GMTICKET_GET = 0x1304,  // worldserver · sin campos
    SMSG_GMTICKET_STATUS = 0x1305,  // worldserver · has_ticket:u8, ticket_id:u32, status:GmTicketStatus, category:GmTicketCategory, position_in_queue:u16, created_at:u64
    SMSG_GMTICKET_RESPONSE = 0x1306,  // worldserver · ticket_id:u32, response:string
    CMSG_GMTICKET_NEED_MORE_HELP = 0x1307,  // worldserver · ticket_id:u32
    CMSG_REPORT_PLAYER = 0x1310,  // worldserver · target_guid:u64, category:ReportCategory, comment:string
    SMSG_REPORT_RESULT = 0x1311,  // worldserver · result:ReportResult
    SMSG_GM_MESSAGE = 0x1320,  // worldserver · kind:GmMessageKind, text:string
    SMSG_GM_COMMAND_RESULT = 0x1321,  // worldserver · command:string, result:GmCommandResult, text:string
    SMSG_SANCTION_NOTICE = 0x1322,  // worldserver · kind:SanctionKindWire, player_reason:string, ends_at:u64
    SMSG_FROZEN_STATE = 0x1323,  // worldserver · frozen:u8
    SMSG_GM_SUMMON_REQUEST = 0x1324,  // worldserver · gm_name:string, expires_in_s:u16
    CMSG_GM_SUMMON_RESPONSE = 0x1325,  // worldserver · accept:u8
    CMSG_ACHIEVEMENT_LIST_QUERY = 0x1401,  // worldserver · character_guid:u64
    SMSG_ALL_ACHIEVEMENTS = 0x1402,  // worldserver · character_guid:u64, total_points:u32, final:u8, achievements:[achievement_id:u32, earned_at:u64]
    SMSG_CRITERIA_UPDATE = 0x1403,  // worldserver · criteria:[criteria_id:u32, counter:u32]
    SMSG_ACHIEVEMENT_EARNED = 0x1404,  // worldserver · character_guid:u64, name:string, achievement_id:u32, earned_at:u64
    CMSG_SET_TITLE = 0x1405,  // worldserver · title_id:u32, show_in_chat:u8
    SMSG_SET_TITLE_RESULT = 0x1406,  // worldserver · result:TitleResult, title_id:u32
    SMSG_TITLE_CHANGED = 0x1407,  // worldserver · character_guid:u64, title_id:u32, show_in_chat:u8
    SMSG_KNOWN_TITLES = 0x1408,  // worldserver · active_title:u32, show_in_chat:u8, titles:[title_id:u32]
    SMSG_TITLE_EARNED = 0x1409,  // worldserver · title_id:u32
    SMSG_TITLE_LOST = 0x140A,  // worldserver · title_id:u32
    CMSG_LEADERBOARD_QUERY = 0x140B,  // worldserver · board:LeaderboardBoard, faction_side:u8, page:u8
    SMSG_LEADERBOARD = 0x140C,  // worldserver · result:LeaderboardResult, board:LeaderboardBoard, faction_side:u8, page:u8, season_id:u32, computed_at:u64, own_rank:u32, own_value:u32, rows:[rank:u32, name:string, faction_side:u8, race_id:u8, class_id:u8, value:u32]
    CMSG_SET_PRIVACY = 0x140D,  // worldserver · hide_public:u8, hide_ingame:u8
    SMSG_PRIVACY = 0x140E,  // worldserver · hide_public:u8, hide_ingame:u8
    CMSG_STATISTICS_QUERY = 0x140F,  // worldserver · sin campos
    SMSG_STATISTICS = 0x1410,  // worldserver · stats:[stat:StatisticId, value:u32]
    SMSG_DUNGEON_OFFER = 0x1901,  // worldserver · dungeon_id:u32, name:string, description:string, min_level:u8, max_level:u8, players_inside:u8, bosses_killed:u8, bosses_total:u8
    CMSG_DUNGEON_ENTER = 0x1902,  // worldserver · dungeon_id:u32
    CMSG_DUNGEON_LEAVE = 0x1903,  // worldserver · sin campos
    CMSG_DUNGEON_RESET = 0x1904,  // worldserver · dungeon_id:u32
    SMSG_DUNGEON_RESULT = 0x1905,  // worldserver · dungeon_id:u32, result:DungeonResult
    SMSG_DUNGEON_STATE = 0x1906,  // worldserver · dungeon_id:u32, name:string, group_size:u8, bosses:[template_id:u32, name:string, killed:u8]
    CMSG_ENCRYPTION_START = 0x2301,  // worldserver · ticket_id:bytes, proof:bytes
    SMSG_ENCRYPTION_READY = 0x2302,  // worldserver · sin campos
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
        case Opcode::SMSG_UNIT_STATS: return 2;
        case Opcode::SMSG_UNIT_HEALTH: return 2;
        case Opcode::CMSG_REQUEST_STATS: return 2;
        case Opcode::CMSG_STAND_STATE_CHANGE: return 2;
        case Opcode::SMSG_STAND_STATE_UPDATE: return 2;
        case Opcode::SMSG_XP_STATE: return 2;
        case Opcode::SMSG_XP_GAINED: return 2;
        case Opcode::SMSG_LEVELUP_INFO: return 2;
        case Opcode::SMSG_LEVELUP_VISUAL: return 2;
        case Opcode::CMSG_SET_SELECTION: return 2;
        case Opcode::CMSG_ATTACK_START: return 2;
        case Opcode::CMSG_ATTACK_STOP: return 2;
        case Opcode::SMSG_ATTACK_START: return 2;
        case Opcode::SMSG_ATTACK_STOP: return 2;
        case Opcode::SMSG_DAMAGE_LOG: return 2;
        case Opcode::SMSG_ATTACK_SWING_ERROR: return 2;
        case Opcode::SMSG_COMBAT_STATE: return 2;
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
        case Opcode::SMSG_PLAYER_DIED: return 2;
        case Opcode::SMSG_UNIT_DIED: return 2;
        case Opcode::CMSG_REPOP_REQUEST: return 2;
        case Opcode::SMSG_DEATH_RELEASE_LOC: return 2;
        case Opcode::SMSG_CORPSE_LOCATION: return 2;
        case Opcode::CMSG_RECLAIM_CORPSE: return 2;
        case Opcode::CMSG_SPIRIT_HEALER_ACTIVATE: return 2;
        case Opcode::SMSG_RESURRECT_REQUEST: return 2;
        case Opcode::CMSG_RESURRECT_RESPONSE: return 2;
        case Opcode::SMSG_RESURRECTED: return 2;
        case Opcode::SMSG_DEATH_ACTION_FAILED: return 2;
        case Opcode::CMSG_CREATURE_QUERY: return 2;
        case Opcode::SMSG_CREATURE_QUERY_RESPONSE: return 2;
        case Opcode::SMSG_AI_REACTION: return 2;
        case Opcode::CMSG_GOSSIP_HELLO: return 2;
        case Opcode::SMSG_GOSSIP_MENU: return 2;
        case Opcode::CMSG_GOSSIP_SELECT_OPTION: return 2;
        case Opcode::SMSG_GOSSIP_CLOSE: return 2;
        case Opcode::SMSG_GOSSIP_FAILED: return 2;
        case Opcode::SMSG_GROUND_ZONE: return 2;
        case Opcode::SMSG_GROUND_ZONE_REMOVED: return 2;
        case Opcode::SMSG_ENCOUNTER: return 2;
        case Opcode::CMSG_ITEM_QUERY: return 2;
        case Opcode::SMSG_ITEM_QUERY_RESPONSE: return 2;
        case Opcode::SMSG_ITEM_INSTANCE_DATA: return 2;
        case Opcode::SMSG_DURABILITY_UPDATE: return 2;
        case Opcode::CMSG_USE_ITEM: return 2;
        case Opcode::SMSG_USE_ITEM_RESULT: return 2;
        case Opcode::SMSG_INVENTORY_FULL: return 2;
        case Opcode::SMSG_INVENTORY_UPDATE: return 2;
        case Opcode::SMSG_INVENTORY_ERROR: return 2;
        case Opcode::CMSG_SWAP_ITEM: return 2;
        case Opcode::CMSG_SPLIT_ITEM: return 2;
        case Opcode::CMSG_EQUIP_ITEM: return 2;
        case Opcode::CMSG_AUTOSTORE_ITEM: return 2;
        case Opcode::CMSG_DESTROY_ITEM: return 2;
        case Opcode::CMSG_LIST_INVENTORY: return 2;
        case Opcode::SMSG_LIST_INVENTORY: return 2;
        case Opcode::CMSG_BUY_ITEM: return 2;
        case Opcode::CMSG_SELL_ITEM: return 2;
        case Opcode::CMSG_BUYBACK_ITEM: return 2;
        case Opcode::CMSG_REPAIR_ITEM: return 2;
        case Opcode::SMSG_VENDOR_RESULT: return 2;
        case Opcode::SMSG_BUYBACK_LIST: return 2;
        case Opcode::SMSG_MONEY_UPDATE: return 2;
        case Opcode::CMSG_INITIATE_TRADE: return 2;
        case Opcode::CMSG_BEGIN_TRADE: return 2;
        case Opcode::CMSG_SET_TRADE_ITEM: return 2;
        case Opcode::CMSG_CLEAR_TRADE_ITEM: return 2;
        case Opcode::CMSG_SET_TRADE_MONEY: return 2;
        case Opcode::CMSG_ACCEPT_TRADE: return 2;
        case Opcode::CMSG_UNACCEPT_TRADE: return 2;
        case Opcode::CMSG_CANCEL_TRADE: return 2;
        case Opcode::SMSG_TRADE_STATUS: return 2;
        case Opcode::SMSG_TRADE_UPDATE: return 2;
        case Opcode::CMSG_GET_MAIL_LIST: return 2;
        case Opcode::SMSG_MAIL_LIST: return 2;
        case Opcode::CMSG_MAIL_TAKE_ITEM: return 2;
        case Opcode::CMSG_MAIL_TAKE_MONEY: return 2;
        case Opcode::CMSG_MAIL_DELETE: return 2;
        case Opcode::SMSG_MAIL_RESULT: return 2;
        case Opcode::SMSG_NEW_MAIL: return 2;
        case Opcode::CMSG_LOOT: return 2;
        case Opcode::SMSG_LOOT_RESPONSE: return 2;
        case Opcode::CMSG_AUTOSTORE_LOOT_ITEM: return 2;
        case Opcode::CMSG_LOOT_MONEY: return 2;
        case Opcode::CMSG_LOOT_RELEASE: return 2;
        case Opcode::SMSG_LOOT_REMOVED: return 2;
        case Opcode::SMSG_LOOT_RELEASE: return 2;
        case Opcode::SMSG_LOOT_MONEY_CLEARED: return 2;
        case Opcode::SMSG_LOOT_MONEY_NOTIFY: return 2;
        case Opcode::SMSG_LOOT_ACTION_FAILED: return 2;
        case Opcode::CMSG_AUTOLOOT_ALL: return 2;
        case Opcode::SMSG_LOOT_AVAILABLE: return 2;
        case Opcode::SMSG_LOOT_PENDING: return 2;
        case Opcode::SMSG_LOOT_START_ROLL: return 2;
        case Opcode::CMSG_LOOT_ROLL: return 2;
        case Opcode::SMSG_LOOT_ROLL: return 2;
        case Opcode::SMSG_LOOT_ROLL_WON: return 2;
        case Opcode::SMSG_LOOT_ALL_PASSED: return 2;
        case Opcode::CMSG_LOOT_MASTER_GIVE: return 2;
        case Opcode::SMSG_LOOT_MASTER_LIST: return 2;
        case Opcode::CMSG_LEARN_PROFESSION: return 2;
        case Opcode::SMSG_LEARN_PROFESSION_RESULT: return 2;
        case Opcode::CMSG_UNLEARN_PROFESSION: return 2;
        case Opcode::CMSG_LEARN_RECIPE: return 2;
        case Opcode::SMSG_LEARN_RECIPE_RESULT: return 2;
        case Opcode::SMSG_PROFESSIONS: return 2;
        case Opcode::SMSG_SKILL_UPDATE: return 2;
        case Opcode::CMSG_GATHER: return 2;
        case Opcode::SMSG_GATHER_START: return 2;
        case Opcode::SMSG_GATHER_RESULT: return 2;
        case Opcode::CMSG_CRAFT: return 2;
        case Opcode::SMSG_CRAFT_START: return 2;
        case Opcode::SMSG_CRAFT_RESULT: return 2;
        case Opcode::CMSG_CRAFT_CANCEL: return 2;
        case Opcode::CMSG_MESSAGECHAT: return 2;
        case Opcode::SMSG_MESSAGECHAT: return 2;
        case Opcode::SMSG_CHAT_PLAYER_NOT_AVAILABLE: return 2;
        case Opcode::CMSG_JOIN_CHANNEL: return 2;
        case Opcode::CMSG_LEAVE_CHANNEL: return 2;
        case Opcode::SMSG_CHANNEL_NOTIFY: return 2;
        case Opcode::SMSG_CHAT_RESTRICTED: return 2;
        case Opcode::SMSG_SERVER_MESSAGE: return 1;
        case Opcode::SMSG_FRIEND_LIST: return 2;
        case Opcode::CMSG_ADD_FRIEND: return 2;
        case Opcode::CMSG_DEL_FRIEND: return 2;
        case Opcode::SMSG_FRIEND_STATUS: return 2;
        case Opcode::CMSG_ADD_IGNORE: return 2;
        case Opcode::CMSG_DEL_IGNORE: return 2;
        case Opcode::CMSG_SET_APPEAR_OFFLINE: return 2;
        case Opcode::SMSG_APPEAR_OFFLINE: return 2;
        case Opcode::CMSG_GROUP_INVITE: return 2;
        case Opcode::SMSG_GROUP_INVITE: return 2;
        case Opcode::CMSG_GROUP_ACCEPT: return 2;
        case Opcode::CMSG_GROUP_DECLINE: return 2;
        case Opcode::CMSG_GROUP_UNINVITE: return 2;
        case Opcode::CMSG_GROUP_LEAVE: return 2;
        case Opcode::CMSG_GROUP_SET_LEADER: return 2;
        case Opcode::CMSG_GROUP_SET_LOOT: return 2;
        case Opcode::SMSG_GROUP_LIST: return 2;
        case Opcode::CMSG_GUILD_CREATE: return 2;
        case Opcode::CMSG_GUILD_INVITE: return 2;
        case Opcode::SMSG_GUILD_INVITE: return 2;
        case Opcode::CMSG_GUILD_ACCEPT: return 2;
        case Opcode::CMSG_GUILD_DECLINE: return 2;
        case Opcode::CMSG_GUILD_ROSTER: return 2;
        case Opcode::SMSG_GUILD_ROSTER: return 2;
        case Opcode::CMSG_GUILD_LEAVE: return 2;
        case Opcode::CMSG_GUILD_REMOVE: return 2;
        case Opcode::CMSG_GUILD_MOTD: return 2;
        case Opcode::CMSG_GUILD_RANKS: return 2;
        case Opcode::CMSG_GUILD_PROMOTE: return 2;
        case Opcode::CMSG_GUILD_DEMOTE: return 2;
        case Opcode::CMSG_GUILD_SET_LEADER: return 2;
        case Opcode::SMSG_GUILD_EVENT: return 2;
        case Opcode::SMSG_SOCIAL_RESULT: return 2;
        case Opcode::CMSG_QUESTGIVER_STATUS_QUERY: return 2;
        case Opcode::SMSG_QUESTGIVER_STATUS: return 2;
        case Opcode::CMSG_QUESTGIVER_HELLO: return 2;
        case Opcode::SMSG_QUESTGIVER_QUEST_LIST: return 2;
        case Opcode::CMSG_QUESTGIVER_QUERY_QUEST: return 2;
        case Opcode::SMSG_QUEST_DETAILS: return 2;
        case Opcode::CMSG_QUESTGIVER_ACCEPT_QUEST: return 2;
        case Opcode::SMSG_QUEST_RESULT: return 2;
        case Opcode::SMSG_QUESTUPDATE_PROGRESS: return 2;
        case Opcode::SMSG_QUESTUPDATE_COMPLETE: return 2;
        case Opcode::SMSG_QUESTUPDATE_FAILED: return 2;
        case Opcode::CMSG_QUESTGIVER_COMPLETE_QUEST: return 2;
        case Opcode::SMSG_QUESTGIVER_OFFER_REWARD: return 2;
        case Opcode::CMSG_QUESTGIVER_CHOOSE_REWARD: return 2;
        case Opcode::SMSG_QUEST_REWARD: return 2;
        case Opcode::CMSG_QUESTLOG_REMOVE_QUEST: return 2;
        case Opcode::SMSG_QUEST_LOG: return 2;
        case Opcode::SMSG_REPUTATION_LIST: return 2;
        case Opcode::SMSG_REPUTATION_UPDATE: return 2;
        case Opcode::CMSG_SET_WATCHED_FACTION: return 2;
        case Opcode::SMSG_QUEST_AREAS: return 2;
        case Opcode::SMSG_ZONE_CHANGED: return 2;
        case Opcode::SMSG_EXPLORATION: return 2;
        case Opcode::CMSG_BINDER_ACTIVATE: return 2;
        case Opcode::SMSG_BIND_POINT: return 2;
        case Opcode::CMSG_USE_HEARTHSTONE: return 2;
        case Opcode::SMSG_HEARTHSTONE_RESULT: return 2;
        case Opcode::SMSG_TELEPORT: return 2;
        case Opcode::CMSG_TAXI_NODES: return 2;
        case Opcode::SMSG_TAXI_NODES: return 2;
        case Opcode::CMSG_ACTIVATE_TAXI: return 2;
        case Opcode::SMSG_TAXI_RESULT: return 2;
        case Opcode::SMSG_TAXI_NODE_DISCOVERED: return 2;
        case Opcode::SMSG_MAP_PLACES: return 2;
        case Opcode::CMSG_SHIP_ROUTES: return 2;
        case Opcode::SMSG_SHIP_ROUTES: return 2;
        case Opcode::CMSG_SHIP_BOARD: return 2;
        case Opcode::SMSG_SHIP_RESULT: return 2;
        case Opcode::CMSG_BATTLE_STATE_QUERY: return 2;
        case Opcode::SMSG_BATTLE_STATE: return 2;
        case Opcode::CMSG_BATTLE_CHOOSE: return 2;
        case Opcode::CMSG_BATTLE_CANCEL_CHOICE: return 2;
        case Opcode::SMSG_BATTLE_CHOICE_RESULT: return 2;
        case Opcode::SMSG_BATTLE_RESULT: return 2;
        case Opcode::CMSG_BATTLE_CHRONICLE: return 2;
        case Opcode::SMSG_BATTLE_CHRONICLE: return 2;
        case Opcode::SMSG_HONOR_UPDATE: return 2;
        case Opcode::SMSG_BATTLE_BELL_WARNING: return 2;
        case Opcode::CMSG_SET_CHRONICLE_OPT_IN: return 2;
        case Opcode::SMSG_CHRONICLE_OPT_IN: return 2;
        case Opcode::CMSG_GMTICKET_CREATE: return 2;
        case Opcode::SMSG_GMTICKET_RESULT: return 2;
        case Opcode::CMSG_GMTICKET_UPDATE_TEXT: return 2;
        case Opcode::CMSG_GMTICKET_DELETE: return 2;
        case Opcode::CMSG_GMTICKET_GET: return 2;
        case Opcode::SMSG_GMTICKET_STATUS: return 2;
        case Opcode::SMSG_GMTICKET_RESPONSE: return 2;
        case Opcode::CMSG_GMTICKET_NEED_MORE_HELP: return 2;
        case Opcode::CMSG_REPORT_PLAYER: return 2;
        case Opcode::SMSG_REPORT_RESULT: return 2;
        case Opcode::SMSG_GM_MESSAGE: return 2;
        case Opcode::SMSG_GM_COMMAND_RESULT: return 2;
        case Opcode::SMSG_SANCTION_NOTICE: return 2;
        case Opcode::SMSG_FROZEN_STATE: return 2;
        case Opcode::SMSG_GM_SUMMON_REQUEST: return 2;
        case Opcode::CMSG_GM_SUMMON_RESPONSE: return 2;
        case Opcode::CMSG_ACHIEVEMENT_LIST_QUERY: return 2;
        case Opcode::SMSG_ALL_ACHIEVEMENTS: return 2;
        case Opcode::SMSG_CRITERIA_UPDATE: return 2;
        case Opcode::SMSG_ACHIEVEMENT_EARNED: return 2;
        case Opcode::CMSG_SET_TITLE: return 2;
        case Opcode::SMSG_SET_TITLE_RESULT: return 2;
        case Opcode::SMSG_TITLE_CHANGED: return 2;
        case Opcode::SMSG_KNOWN_TITLES: return 2;
        case Opcode::SMSG_TITLE_EARNED: return 2;
        case Opcode::SMSG_TITLE_LOST: return 2;
        case Opcode::CMSG_LEADERBOARD_QUERY: return 2;
        case Opcode::SMSG_LEADERBOARD: return 2;
        case Opcode::CMSG_SET_PRIVACY: return 2;
        case Opcode::SMSG_PRIVACY: return 2;
        case Opcode::CMSG_STATISTICS_QUERY: return 2;
        case Opcode::SMSG_STATISTICS: return 2;
        case Opcode::SMSG_DUNGEON_OFFER: return 2;
        case Opcode::CMSG_DUNGEON_ENTER: return 2;
        case Opcode::CMSG_DUNGEON_LEAVE: return 2;
        case Opcode::CMSG_DUNGEON_RESET: return 2;
        case Opcode::SMSG_DUNGEON_RESULT: return 2;
        case Opcode::SMSG_DUNGEON_STATE: return 2;
        case Opcode::CMSG_ENCRYPTION_START: return 0;
        case Opcode::SMSG_ENCRYPTION_READY: return 0;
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
        case Opcode::SMSG_UNIT_STATS: return "SMSG_UNIT_STATS";
        case Opcode::SMSG_UNIT_HEALTH: return "SMSG_UNIT_HEALTH";
        case Opcode::CMSG_REQUEST_STATS: return "CMSG_REQUEST_STATS";
        case Opcode::CMSG_STAND_STATE_CHANGE: return "CMSG_STAND_STATE_CHANGE";
        case Opcode::SMSG_STAND_STATE_UPDATE: return "SMSG_STAND_STATE_UPDATE";
        case Opcode::SMSG_XP_STATE: return "SMSG_XP_STATE";
        case Opcode::SMSG_XP_GAINED: return "SMSG_XP_GAINED";
        case Opcode::SMSG_LEVELUP_INFO: return "SMSG_LEVELUP_INFO";
        case Opcode::SMSG_LEVELUP_VISUAL: return "SMSG_LEVELUP_VISUAL";
        case Opcode::CMSG_SET_SELECTION: return "CMSG_SET_SELECTION";
        case Opcode::CMSG_ATTACK_START: return "CMSG_ATTACK_START";
        case Opcode::CMSG_ATTACK_STOP: return "CMSG_ATTACK_STOP";
        case Opcode::SMSG_ATTACK_START: return "SMSG_ATTACK_START";
        case Opcode::SMSG_ATTACK_STOP: return "SMSG_ATTACK_STOP";
        case Opcode::SMSG_DAMAGE_LOG: return "SMSG_DAMAGE_LOG";
        case Opcode::SMSG_ATTACK_SWING_ERROR: return "SMSG_ATTACK_SWING_ERROR";
        case Opcode::SMSG_COMBAT_STATE: return "SMSG_COMBAT_STATE";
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
        case Opcode::SMSG_PLAYER_DIED: return "SMSG_PLAYER_DIED";
        case Opcode::SMSG_UNIT_DIED: return "SMSG_UNIT_DIED";
        case Opcode::CMSG_REPOP_REQUEST: return "CMSG_REPOP_REQUEST";
        case Opcode::SMSG_DEATH_RELEASE_LOC: return "SMSG_DEATH_RELEASE_LOC";
        case Opcode::SMSG_CORPSE_LOCATION: return "SMSG_CORPSE_LOCATION";
        case Opcode::CMSG_RECLAIM_CORPSE: return "CMSG_RECLAIM_CORPSE";
        case Opcode::CMSG_SPIRIT_HEALER_ACTIVATE: return "CMSG_SPIRIT_HEALER_ACTIVATE";
        case Opcode::SMSG_RESURRECT_REQUEST: return "SMSG_RESURRECT_REQUEST";
        case Opcode::CMSG_RESURRECT_RESPONSE: return "CMSG_RESURRECT_RESPONSE";
        case Opcode::SMSG_RESURRECTED: return "SMSG_RESURRECTED";
        case Opcode::SMSG_DEATH_ACTION_FAILED: return "SMSG_DEATH_ACTION_FAILED";
        case Opcode::CMSG_CREATURE_QUERY: return "CMSG_CREATURE_QUERY";
        case Opcode::SMSG_CREATURE_QUERY_RESPONSE: return "SMSG_CREATURE_QUERY_RESPONSE";
        case Opcode::SMSG_AI_REACTION: return "SMSG_AI_REACTION";
        case Opcode::CMSG_GOSSIP_HELLO: return "CMSG_GOSSIP_HELLO";
        case Opcode::SMSG_GOSSIP_MENU: return "SMSG_GOSSIP_MENU";
        case Opcode::CMSG_GOSSIP_SELECT_OPTION: return "CMSG_GOSSIP_SELECT_OPTION";
        case Opcode::SMSG_GOSSIP_CLOSE: return "SMSG_GOSSIP_CLOSE";
        case Opcode::SMSG_GOSSIP_FAILED: return "SMSG_GOSSIP_FAILED";
        case Opcode::SMSG_GROUND_ZONE: return "SMSG_GROUND_ZONE";
        case Opcode::SMSG_GROUND_ZONE_REMOVED: return "SMSG_GROUND_ZONE_REMOVED";
        case Opcode::SMSG_ENCOUNTER: return "SMSG_ENCOUNTER";
        case Opcode::CMSG_ITEM_QUERY: return "CMSG_ITEM_QUERY";
        case Opcode::SMSG_ITEM_QUERY_RESPONSE: return "SMSG_ITEM_QUERY_RESPONSE";
        case Opcode::SMSG_ITEM_INSTANCE_DATA: return "SMSG_ITEM_INSTANCE_DATA";
        case Opcode::SMSG_DURABILITY_UPDATE: return "SMSG_DURABILITY_UPDATE";
        case Opcode::CMSG_USE_ITEM: return "CMSG_USE_ITEM";
        case Opcode::SMSG_USE_ITEM_RESULT: return "SMSG_USE_ITEM_RESULT";
        case Opcode::SMSG_INVENTORY_FULL: return "SMSG_INVENTORY_FULL";
        case Opcode::SMSG_INVENTORY_UPDATE: return "SMSG_INVENTORY_UPDATE";
        case Opcode::SMSG_INVENTORY_ERROR: return "SMSG_INVENTORY_ERROR";
        case Opcode::CMSG_SWAP_ITEM: return "CMSG_SWAP_ITEM";
        case Opcode::CMSG_SPLIT_ITEM: return "CMSG_SPLIT_ITEM";
        case Opcode::CMSG_EQUIP_ITEM: return "CMSG_EQUIP_ITEM";
        case Opcode::CMSG_AUTOSTORE_ITEM: return "CMSG_AUTOSTORE_ITEM";
        case Opcode::CMSG_DESTROY_ITEM: return "CMSG_DESTROY_ITEM";
        case Opcode::CMSG_LIST_INVENTORY: return "CMSG_LIST_INVENTORY";
        case Opcode::SMSG_LIST_INVENTORY: return "SMSG_LIST_INVENTORY";
        case Opcode::CMSG_BUY_ITEM: return "CMSG_BUY_ITEM";
        case Opcode::CMSG_SELL_ITEM: return "CMSG_SELL_ITEM";
        case Opcode::CMSG_BUYBACK_ITEM: return "CMSG_BUYBACK_ITEM";
        case Opcode::CMSG_REPAIR_ITEM: return "CMSG_REPAIR_ITEM";
        case Opcode::SMSG_VENDOR_RESULT: return "SMSG_VENDOR_RESULT";
        case Opcode::SMSG_BUYBACK_LIST: return "SMSG_BUYBACK_LIST";
        case Opcode::SMSG_MONEY_UPDATE: return "SMSG_MONEY_UPDATE";
        case Opcode::CMSG_INITIATE_TRADE: return "CMSG_INITIATE_TRADE";
        case Opcode::CMSG_BEGIN_TRADE: return "CMSG_BEGIN_TRADE";
        case Opcode::CMSG_SET_TRADE_ITEM: return "CMSG_SET_TRADE_ITEM";
        case Opcode::CMSG_CLEAR_TRADE_ITEM: return "CMSG_CLEAR_TRADE_ITEM";
        case Opcode::CMSG_SET_TRADE_MONEY: return "CMSG_SET_TRADE_MONEY";
        case Opcode::CMSG_ACCEPT_TRADE: return "CMSG_ACCEPT_TRADE";
        case Opcode::CMSG_UNACCEPT_TRADE: return "CMSG_UNACCEPT_TRADE";
        case Opcode::CMSG_CANCEL_TRADE: return "CMSG_CANCEL_TRADE";
        case Opcode::SMSG_TRADE_STATUS: return "SMSG_TRADE_STATUS";
        case Opcode::SMSG_TRADE_UPDATE: return "SMSG_TRADE_UPDATE";
        case Opcode::CMSG_GET_MAIL_LIST: return "CMSG_GET_MAIL_LIST";
        case Opcode::SMSG_MAIL_LIST: return "SMSG_MAIL_LIST";
        case Opcode::CMSG_MAIL_TAKE_ITEM: return "CMSG_MAIL_TAKE_ITEM";
        case Opcode::CMSG_MAIL_TAKE_MONEY: return "CMSG_MAIL_TAKE_MONEY";
        case Opcode::CMSG_MAIL_DELETE: return "CMSG_MAIL_DELETE";
        case Opcode::SMSG_MAIL_RESULT: return "SMSG_MAIL_RESULT";
        case Opcode::SMSG_NEW_MAIL: return "SMSG_NEW_MAIL";
        case Opcode::CMSG_LOOT: return "CMSG_LOOT";
        case Opcode::SMSG_LOOT_RESPONSE: return "SMSG_LOOT_RESPONSE";
        case Opcode::CMSG_AUTOSTORE_LOOT_ITEM: return "CMSG_AUTOSTORE_LOOT_ITEM";
        case Opcode::CMSG_LOOT_MONEY: return "CMSG_LOOT_MONEY";
        case Opcode::CMSG_LOOT_RELEASE: return "CMSG_LOOT_RELEASE";
        case Opcode::SMSG_LOOT_REMOVED: return "SMSG_LOOT_REMOVED";
        case Opcode::SMSG_LOOT_RELEASE: return "SMSG_LOOT_RELEASE";
        case Opcode::SMSG_LOOT_MONEY_CLEARED: return "SMSG_LOOT_MONEY_CLEARED";
        case Opcode::SMSG_LOOT_MONEY_NOTIFY: return "SMSG_LOOT_MONEY_NOTIFY";
        case Opcode::SMSG_LOOT_ACTION_FAILED: return "SMSG_LOOT_ACTION_FAILED";
        case Opcode::CMSG_AUTOLOOT_ALL: return "CMSG_AUTOLOOT_ALL";
        case Opcode::SMSG_LOOT_AVAILABLE: return "SMSG_LOOT_AVAILABLE";
        case Opcode::SMSG_LOOT_PENDING: return "SMSG_LOOT_PENDING";
        case Opcode::SMSG_LOOT_START_ROLL: return "SMSG_LOOT_START_ROLL";
        case Opcode::CMSG_LOOT_ROLL: return "CMSG_LOOT_ROLL";
        case Opcode::SMSG_LOOT_ROLL: return "SMSG_LOOT_ROLL";
        case Opcode::SMSG_LOOT_ROLL_WON: return "SMSG_LOOT_ROLL_WON";
        case Opcode::SMSG_LOOT_ALL_PASSED: return "SMSG_LOOT_ALL_PASSED";
        case Opcode::CMSG_LOOT_MASTER_GIVE: return "CMSG_LOOT_MASTER_GIVE";
        case Opcode::SMSG_LOOT_MASTER_LIST: return "SMSG_LOOT_MASTER_LIST";
        case Opcode::CMSG_LEARN_PROFESSION: return "CMSG_LEARN_PROFESSION";
        case Opcode::SMSG_LEARN_PROFESSION_RESULT: return "SMSG_LEARN_PROFESSION_RESULT";
        case Opcode::CMSG_UNLEARN_PROFESSION: return "CMSG_UNLEARN_PROFESSION";
        case Opcode::CMSG_LEARN_RECIPE: return "CMSG_LEARN_RECIPE";
        case Opcode::SMSG_LEARN_RECIPE_RESULT: return "SMSG_LEARN_RECIPE_RESULT";
        case Opcode::SMSG_PROFESSIONS: return "SMSG_PROFESSIONS";
        case Opcode::SMSG_SKILL_UPDATE: return "SMSG_SKILL_UPDATE";
        case Opcode::CMSG_GATHER: return "CMSG_GATHER";
        case Opcode::SMSG_GATHER_START: return "SMSG_GATHER_START";
        case Opcode::SMSG_GATHER_RESULT: return "SMSG_GATHER_RESULT";
        case Opcode::CMSG_CRAFT: return "CMSG_CRAFT";
        case Opcode::SMSG_CRAFT_START: return "SMSG_CRAFT_START";
        case Opcode::SMSG_CRAFT_RESULT: return "SMSG_CRAFT_RESULT";
        case Opcode::CMSG_CRAFT_CANCEL: return "CMSG_CRAFT_CANCEL";
        case Opcode::CMSG_MESSAGECHAT: return "CMSG_MESSAGECHAT";
        case Opcode::SMSG_MESSAGECHAT: return "SMSG_MESSAGECHAT";
        case Opcode::SMSG_CHAT_PLAYER_NOT_AVAILABLE: return "SMSG_CHAT_PLAYER_NOT_AVAILABLE";
        case Opcode::CMSG_JOIN_CHANNEL: return "CMSG_JOIN_CHANNEL";
        case Opcode::CMSG_LEAVE_CHANNEL: return "CMSG_LEAVE_CHANNEL";
        case Opcode::SMSG_CHANNEL_NOTIFY: return "SMSG_CHANNEL_NOTIFY";
        case Opcode::SMSG_CHAT_RESTRICTED: return "SMSG_CHAT_RESTRICTED";
        case Opcode::SMSG_SERVER_MESSAGE: return "SMSG_SERVER_MESSAGE";
        case Opcode::SMSG_FRIEND_LIST: return "SMSG_FRIEND_LIST";
        case Opcode::CMSG_ADD_FRIEND: return "CMSG_ADD_FRIEND";
        case Opcode::CMSG_DEL_FRIEND: return "CMSG_DEL_FRIEND";
        case Opcode::SMSG_FRIEND_STATUS: return "SMSG_FRIEND_STATUS";
        case Opcode::CMSG_ADD_IGNORE: return "CMSG_ADD_IGNORE";
        case Opcode::CMSG_DEL_IGNORE: return "CMSG_DEL_IGNORE";
        case Opcode::CMSG_SET_APPEAR_OFFLINE: return "CMSG_SET_APPEAR_OFFLINE";
        case Opcode::SMSG_APPEAR_OFFLINE: return "SMSG_APPEAR_OFFLINE";
        case Opcode::CMSG_GROUP_INVITE: return "CMSG_GROUP_INVITE";
        case Opcode::SMSG_GROUP_INVITE: return "SMSG_GROUP_INVITE";
        case Opcode::CMSG_GROUP_ACCEPT: return "CMSG_GROUP_ACCEPT";
        case Opcode::CMSG_GROUP_DECLINE: return "CMSG_GROUP_DECLINE";
        case Opcode::CMSG_GROUP_UNINVITE: return "CMSG_GROUP_UNINVITE";
        case Opcode::CMSG_GROUP_LEAVE: return "CMSG_GROUP_LEAVE";
        case Opcode::CMSG_GROUP_SET_LEADER: return "CMSG_GROUP_SET_LEADER";
        case Opcode::CMSG_GROUP_SET_LOOT: return "CMSG_GROUP_SET_LOOT";
        case Opcode::SMSG_GROUP_LIST: return "SMSG_GROUP_LIST";
        case Opcode::CMSG_GUILD_CREATE: return "CMSG_GUILD_CREATE";
        case Opcode::CMSG_GUILD_INVITE: return "CMSG_GUILD_INVITE";
        case Opcode::SMSG_GUILD_INVITE: return "SMSG_GUILD_INVITE";
        case Opcode::CMSG_GUILD_ACCEPT: return "CMSG_GUILD_ACCEPT";
        case Opcode::CMSG_GUILD_DECLINE: return "CMSG_GUILD_DECLINE";
        case Opcode::CMSG_GUILD_ROSTER: return "CMSG_GUILD_ROSTER";
        case Opcode::SMSG_GUILD_ROSTER: return "SMSG_GUILD_ROSTER";
        case Opcode::CMSG_GUILD_LEAVE: return "CMSG_GUILD_LEAVE";
        case Opcode::CMSG_GUILD_REMOVE: return "CMSG_GUILD_REMOVE";
        case Opcode::CMSG_GUILD_MOTD: return "CMSG_GUILD_MOTD";
        case Opcode::CMSG_GUILD_RANKS: return "CMSG_GUILD_RANKS";
        case Opcode::CMSG_GUILD_PROMOTE: return "CMSG_GUILD_PROMOTE";
        case Opcode::CMSG_GUILD_DEMOTE: return "CMSG_GUILD_DEMOTE";
        case Opcode::CMSG_GUILD_SET_LEADER: return "CMSG_GUILD_SET_LEADER";
        case Opcode::SMSG_GUILD_EVENT: return "SMSG_GUILD_EVENT";
        case Opcode::SMSG_SOCIAL_RESULT: return "SMSG_SOCIAL_RESULT";
        case Opcode::CMSG_QUESTGIVER_STATUS_QUERY: return "CMSG_QUESTGIVER_STATUS_QUERY";
        case Opcode::SMSG_QUESTGIVER_STATUS: return "SMSG_QUESTGIVER_STATUS";
        case Opcode::CMSG_QUESTGIVER_HELLO: return "CMSG_QUESTGIVER_HELLO";
        case Opcode::SMSG_QUESTGIVER_QUEST_LIST: return "SMSG_QUESTGIVER_QUEST_LIST";
        case Opcode::CMSG_QUESTGIVER_QUERY_QUEST: return "CMSG_QUESTGIVER_QUERY_QUEST";
        case Opcode::SMSG_QUEST_DETAILS: return "SMSG_QUEST_DETAILS";
        case Opcode::CMSG_QUESTGIVER_ACCEPT_QUEST: return "CMSG_QUESTGIVER_ACCEPT_QUEST";
        case Opcode::SMSG_QUEST_RESULT: return "SMSG_QUEST_RESULT";
        case Opcode::SMSG_QUESTUPDATE_PROGRESS: return "SMSG_QUESTUPDATE_PROGRESS";
        case Opcode::SMSG_QUESTUPDATE_COMPLETE: return "SMSG_QUESTUPDATE_COMPLETE";
        case Opcode::SMSG_QUESTUPDATE_FAILED: return "SMSG_QUESTUPDATE_FAILED";
        case Opcode::CMSG_QUESTGIVER_COMPLETE_QUEST: return "CMSG_QUESTGIVER_COMPLETE_QUEST";
        case Opcode::SMSG_QUESTGIVER_OFFER_REWARD: return "SMSG_QUESTGIVER_OFFER_REWARD";
        case Opcode::CMSG_QUESTGIVER_CHOOSE_REWARD: return "CMSG_QUESTGIVER_CHOOSE_REWARD";
        case Opcode::SMSG_QUEST_REWARD: return "SMSG_QUEST_REWARD";
        case Opcode::CMSG_QUESTLOG_REMOVE_QUEST: return "CMSG_QUESTLOG_REMOVE_QUEST";
        case Opcode::SMSG_QUEST_LOG: return "SMSG_QUEST_LOG";
        case Opcode::SMSG_REPUTATION_LIST: return "SMSG_REPUTATION_LIST";
        case Opcode::SMSG_REPUTATION_UPDATE: return "SMSG_REPUTATION_UPDATE";
        case Opcode::CMSG_SET_WATCHED_FACTION: return "CMSG_SET_WATCHED_FACTION";
        case Opcode::SMSG_QUEST_AREAS: return "SMSG_QUEST_AREAS";
        case Opcode::SMSG_ZONE_CHANGED: return "SMSG_ZONE_CHANGED";
        case Opcode::SMSG_EXPLORATION: return "SMSG_EXPLORATION";
        case Opcode::CMSG_BINDER_ACTIVATE: return "CMSG_BINDER_ACTIVATE";
        case Opcode::SMSG_BIND_POINT: return "SMSG_BIND_POINT";
        case Opcode::CMSG_USE_HEARTHSTONE: return "CMSG_USE_HEARTHSTONE";
        case Opcode::SMSG_HEARTHSTONE_RESULT: return "SMSG_HEARTHSTONE_RESULT";
        case Opcode::SMSG_TELEPORT: return "SMSG_TELEPORT";
        case Opcode::CMSG_TAXI_NODES: return "CMSG_TAXI_NODES";
        case Opcode::SMSG_TAXI_NODES: return "SMSG_TAXI_NODES";
        case Opcode::CMSG_ACTIVATE_TAXI: return "CMSG_ACTIVATE_TAXI";
        case Opcode::SMSG_TAXI_RESULT: return "SMSG_TAXI_RESULT";
        case Opcode::SMSG_TAXI_NODE_DISCOVERED: return "SMSG_TAXI_NODE_DISCOVERED";
        case Opcode::SMSG_MAP_PLACES: return "SMSG_MAP_PLACES";
        case Opcode::CMSG_SHIP_ROUTES: return "CMSG_SHIP_ROUTES";
        case Opcode::SMSG_SHIP_ROUTES: return "SMSG_SHIP_ROUTES";
        case Opcode::CMSG_SHIP_BOARD: return "CMSG_SHIP_BOARD";
        case Opcode::SMSG_SHIP_RESULT: return "SMSG_SHIP_RESULT";
        case Opcode::CMSG_BATTLE_STATE_QUERY: return "CMSG_BATTLE_STATE_QUERY";
        case Opcode::SMSG_BATTLE_STATE: return "SMSG_BATTLE_STATE";
        case Opcode::CMSG_BATTLE_CHOOSE: return "CMSG_BATTLE_CHOOSE";
        case Opcode::CMSG_BATTLE_CANCEL_CHOICE: return "CMSG_BATTLE_CANCEL_CHOICE";
        case Opcode::SMSG_BATTLE_CHOICE_RESULT: return "SMSG_BATTLE_CHOICE_RESULT";
        case Opcode::SMSG_BATTLE_RESULT: return "SMSG_BATTLE_RESULT";
        case Opcode::CMSG_BATTLE_CHRONICLE: return "CMSG_BATTLE_CHRONICLE";
        case Opcode::SMSG_BATTLE_CHRONICLE: return "SMSG_BATTLE_CHRONICLE";
        case Opcode::SMSG_HONOR_UPDATE: return "SMSG_HONOR_UPDATE";
        case Opcode::SMSG_BATTLE_BELL_WARNING: return "SMSG_BATTLE_BELL_WARNING";
        case Opcode::CMSG_SET_CHRONICLE_OPT_IN: return "CMSG_SET_CHRONICLE_OPT_IN";
        case Opcode::SMSG_CHRONICLE_OPT_IN: return "SMSG_CHRONICLE_OPT_IN";
        case Opcode::CMSG_GMTICKET_CREATE: return "CMSG_GMTICKET_CREATE";
        case Opcode::SMSG_GMTICKET_RESULT: return "SMSG_GMTICKET_RESULT";
        case Opcode::CMSG_GMTICKET_UPDATE_TEXT: return "CMSG_GMTICKET_UPDATE_TEXT";
        case Opcode::CMSG_GMTICKET_DELETE: return "CMSG_GMTICKET_DELETE";
        case Opcode::CMSG_GMTICKET_GET: return "CMSG_GMTICKET_GET";
        case Opcode::SMSG_GMTICKET_STATUS: return "SMSG_GMTICKET_STATUS";
        case Opcode::SMSG_GMTICKET_RESPONSE: return "SMSG_GMTICKET_RESPONSE";
        case Opcode::CMSG_GMTICKET_NEED_MORE_HELP: return "CMSG_GMTICKET_NEED_MORE_HELP";
        case Opcode::CMSG_REPORT_PLAYER: return "CMSG_REPORT_PLAYER";
        case Opcode::SMSG_REPORT_RESULT: return "SMSG_REPORT_RESULT";
        case Opcode::SMSG_GM_MESSAGE: return "SMSG_GM_MESSAGE";
        case Opcode::SMSG_GM_COMMAND_RESULT: return "SMSG_GM_COMMAND_RESULT";
        case Opcode::SMSG_SANCTION_NOTICE: return "SMSG_SANCTION_NOTICE";
        case Opcode::SMSG_FROZEN_STATE: return "SMSG_FROZEN_STATE";
        case Opcode::SMSG_GM_SUMMON_REQUEST: return "SMSG_GM_SUMMON_REQUEST";
        case Opcode::CMSG_GM_SUMMON_RESPONSE: return "CMSG_GM_SUMMON_RESPONSE";
        case Opcode::CMSG_ACHIEVEMENT_LIST_QUERY: return "CMSG_ACHIEVEMENT_LIST_QUERY";
        case Opcode::SMSG_ALL_ACHIEVEMENTS: return "SMSG_ALL_ACHIEVEMENTS";
        case Opcode::SMSG_CRITERIA_UPDATE: return "SMSG_CRITERIA_UPDATE";
        case Opcode::SMSG_ACHIEVEMENT_EARNED: return "SMSG_ACHIEVEMENT_EARNED";
        case Opcode::CMSG_SET_TITLE: return "CMSG_SET_TITLE";
        case Opcode::SMSG_SET_TITLE_RESULT: return "SMSG_SET_TITLE_RESULT";
        case Opcode::SMSG_TITLE_CHANGED: return "SMSG_TITLE_CHANGED";
        case Opcode::SMSG_KNOWN_TITLES: return "SMSG_KNOWN_TITLES";
        case Opcode::SMSG_TITLE_EARNED: return "SMSG_TITLE_EARNED";
        case Opcode::SMSG_TITLE_LOST: return "SMSG_TITLE_LOST";
        case Opcode::CMSG_LEADERBOARD_QUERY: return "CMSG_LEADERBOARD_QUERY";
        case Opcode::SMSG_LEADERBOARD: return "SMSG_LEADERBOARD";
        case Opcode::CMSG_SET_PRIVACY: return "CMSG_SET_PRIVACY";
        case Opcode::SMSG_PRIVACY: return "SMSG_PRIVACY";
        case Opcode::CMSG_STATISTICS_QUERY: return "CMSG_STATISTICS_QUERY";
        case Opcode::SMSG_STATISTICS: return "SMSG_STATISTICS";
        case Opcode::SMSG_DUNGEON_OFFER: return "SMSG_DUNGEON_OFFER";
        case Opcode::CMSG_DUNGEON_ENTER: return "CMSG_DUNGEON_ENTER";
        case Opcode::CMSG_DUNGEON_LEAVE: return "CMSG_DUNGEON_LEAVE";
        case Opcode::CMSG_DUNGEON_RESET: return "CMSG_DUNGEON_RESET";
        case Opcode::SMSG_DUNGEON_RESULT: return "SMSG_DUNGEON_RESULT";
        case Opcode::SMSG_DUNGEON_STATE: return "SMSG_DUNGEON_STATE";
        case Opcode::CMSG_ENCRYPTION_START: return "CMSG_ENCRYPTION_START";
        case Opcode::SMSG_ENCRYPTION_READY: return "SMSG_ENCRYPTION_READY";
    }
    return "UNKNOWN";
}

}  // namespace tf
