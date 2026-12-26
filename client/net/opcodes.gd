# GENERADO por tools/protocol/gen.py a partir de shared/protocol/opcodes.json. No lo edites a mano.
class_name Opcodes
extends RefCounted

const PROTOCOL_VERSION := 3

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

## Forma de un área avisada.
enum GroundShape { GROUND_CIRCLE = 0, GROUND_RING = 1, GROUND_LINE = 2, GROUND_CONE = 3, GROUND_TILES = 4 }

## Aspecto de un área avisada. GROUND_SAFE marca un sitio seguro, no un peligro.
enum GroundStyle { GROUND_DANGER = 0, GROUND_SAFE = 1, GROUND_FIRE = 2, GROUND_POISON = 3, GROUND_WATER = 4, GROUND_SHADOW = 5, GROUND_HOLY = 6, GROUND_INK = 7 }

## Estado del combate contra un jefe.
enum EncounterState { ENCOUNTER_START = 0, ENCOUNTER_PHASE = 1, ENCOUNTER_WON = 2, ENCOUNTER_RESET = 3 }

## Qué abre cada opción del menú de un PNJ (gossip_menu.action). La ventana la abre el sistema dueño (11, 06, 10, 17, 07, 16, 13) al recibir el evento GossipOptionSelected.
enum GossipAction { GOSSIP_ACTION_CLOSE = 0, GOSSIP_ACTION_OPEN_VENDOR = 1, GOSSIP_ACTION_OPEN_TRAINER = 2, GOSSIP_ACTION_OPEN_BANK = 3, GOSSIP_ACTION_BIND_HOME = 4, GOSSIP_ACTION_SPIRIT_HEAL = 5, GOSSIP_ACTION_QUEST_LIST = 6, GOSSIP_ACTION_OPEN_PROFESSION_TRAINER = 7, GOSSIP_ACTION_OPEN_AUCTION = 8, GOSSIP_ACTION_OPEN_BATTLEMASTER = 9, GOSSIP_ACTION_OPEN_FLIGHT_MASTER = 10, GOSSIP_ACTION_TEXT = 11, GOSSIP_ACTION_OPEN_SHIPS = 12 }

## Por qué el servidor no abre la conversación con un PNJ (R18).
enum GossipFailure { GOSSIP_FAILED_NOT_FOUND = 0, GOSSIP_FAILED_TOO_FAR = 1, GOSSIP_FAILED_WRONG_FACTION = 2, GOSSIP_FAILED_DEAD = 3, GOSSIP_FAILED_NPC_BUSY = 4, GOSSIP_FAILED_NO_SERVICE = 5, GOSSIP_FAILED_INVALID_OPTION = 6 }

## Reacción de una criatura que el cliente enseña (el "!" de agresión, huida, evasión, petición de ayuda).
enum AiReaction { AI_REACTION_AGGRO = 0, AI_REACTION_FLEE = 1, AI_REACTION_EVADE = 2, AI_REACTION_CALL_HELP = 3 }

## Cómo trata una criatura a quien se le acerca (R9): huye y nunca pega, solo se defiende o ataca primero. El cliente la usa para el color del nombre.
enum CreatureDisposition { CREATURE_PASSIVE = 0, CREATURE_DEFENSIVE = 1, CREATURE_AGGRESSIVE = 2 }

## Respuesta a CMSG_USE_ITEM (09, "Usar un objeto"). Con USE_ITEM_CAST_FAILED, reason dice por qué (SpellFailReason); con las demás vale 0.
enum UseItemResult { USE_ITEM_OK = 0, USE_ITEM_NOT_FOUND = 1, USE_ITEM_NO_EFFECT = 2, USE_ITEM_REQUIREMENTS = 3, USE_ITEM_CONFIRM_BIND = 4, USE_ITEM_LOCKED = 5, USE_ITEM_CAST_FAILED = 6 }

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

## Resultado de abrir un botín o de recoger una entrada (docs/sistemas/12-botin.md, R9-R13).
enum LootResult { LOOT_OK = 0, LOOT_NOT_FOUND = 1, LOOT_TOO_FAR = 2, LOOT_NO_RIGHTS = 3, LOOT_DEAD = 4, LOOT_NOT_OPEN = 5, LOOT_ALREADY_TAKEN = 6, LOOT_INV_FULL = 7, LOOT_FAILED = 8, LOOT_ROLLING = 9, LOOT_BAD_TARGET = 10 }

## Estado de una entrada del botín (12-botin.md, R11). ROLLING: se está sorteando. ASSIGNED: ganada y pendiente de entregar; solo la ve su ganador.
enum LootSlotState { LOOT_SLOT_AVAILABLE = 0, LOOT_SLOT_TAKING = 1, LOOT_SLOT_TAKEN = 2, LOOT_SLOT_ROLLING = 3, LOOT_SLOT_ASSIGNED = 4 }

## Lo que elige cada uno en una tirada (12-botin.md, R21).
enum LootRollChoice { LOOT_ROLL_PASS = 0, LOOT_ROLL_NEED = 1, LOOT_ROLL_GREED = 2 }

## Resultado de aprender u olvidar una profesión, un rango o una receta (docs/sistemas/13-profesiones-y-fabricacion.md, R1-R7).
enum ProfessionResult { PROF_OK = 0, PROF_UNKNOWN = 1, PROF_NOT_AVAILABLE = 2, PROF_TOO_MANY = 3, PROF_NO_TRAINER = 4, PROF_LEVEL_TOO_LOW = 5, PROF_SKILL_TOO_LOW = 6, PROF_NOT_ENOUGH_MONEY = 7, PROF_MAX_RANK = 8, PROF_NOT_LEARNED = 9, PROF_CANNOT_UNLEARN = 10, PROF_ALREADY_KNOWN = 11, PROF_NOT_CONFIRMED = 12, PROF_UNAVAILABLE = 13 }

## Resultado de recolectar un nodo (13 R22-R25 y 12-botin.md R29-R31).
enum GatherResult { GATHER_OK = 0, GATHER_NO_NODE = 1, GATHER_DEPLETED = 2, GATHER_TOO_FAR = 3, GATHER_NOT_LEARNED = 4, GATHER_SKILL_TOO_LOW = 5, GATHER_NO_TOOL = 6, GATHER_NO_VIGOR = 7, GATHER_INV_FULL = 8, GATHER_INTERRUPTED = 9, GATHER_BUSY = 10, GATHER_UNAVAILABLE = 11 }

## Resultado de fabricar una unidad (13 R12-R19). CRAFT_FAILED = la tirada falló y se perdió la mitad de los materiales.
enum CraftResult { CRAFT_OK = 0, CRAFT_FAILED = 1, CRAFT_UNKNOWN_RECIPE = 2, CRAFT_SKILL_TOO_LOW = 3, CRAFT_MISSING_REAGENTS = 4, CRAFT_NO_TOOL = 5, CRAFT_NO_STATION = 6, CRAFT_INV_FULL = 7, CRAFT_INTERRUPTED = 8, CRAFT_IN_COMBAT = 9, CRAFT_BUSY = 10, CRAFT_DEAD = 11, CRAFT_UNAVAILABLE = 12 }

## Tipo de mensaje de chat (14-chat.md). WHISPER_INFORM solo lo envía el servidor: la copia que recibe quien susurra (R10).
enum ChatMsgType { CHAT_MSG_SAY = 0, CHAT_MSG_YELL = 1, CHAT_MSG_EMOTE = 2, CHAT_MSG_WHISPER = 3, CHAT_MSG_WHISPER_INFORM = 4, CHAT_MSG_PARTY = 5, CHAT_MSG_GUILD = 6, CHAT_MSG_FACTION = 7, CHAT_MSG_CHANNEL = 8 }

## Motivo de SMSG_CHAT_RESTRICTED (14-chat.md). NEW_CHARACTER e INVALID_LINK quedan reservados para cuando se implementen R27 y R23.
enum ChatRestriction { CHAT_RESTRICTED_MUTED = 0, CHAT_RESTRICTED_THROTTLED = 1, CHAT_RESTRICTED_DUPLICATE = 2, CHAT_RESTRICTED_FILTERED = 3, CHAT_RESTRICTED_TOO_LONG = 4, CHAT_RESTRICTED_NEW_CHARACTER = 5, CHAT_RESTRICTED_NOT_IN_TRADE_AREA = 6, CHAT_RESTRICTED_READ_ONLY_CHANNEL = 7, CHAT_RESTRICTED_INVALID_LINK = 8, CHAT_RESTRICTED_NO_REPLY_TARGET = 9, CHAT_RESTRICTED_NOT_IN_GROUP = 10, CHAT_RESTRICTED_NOT_IN_GUILD = 11, CHAT_RESTRICTED_UNAVAILABLE = 12, CHAT_RESTRICTED_INVALID_TYPE = 13 }

## Aviso de SMSG_CHANNEL_NOTIFY (R13).
enum ChatChannelNotify { CHANNEL_JOINED = 0, CHANNEL_LEFT = 1, CHANNEL_ZONE_CHANGED = 2, CHANNEL_NOT_MEMBER = 3, CHANNEL_UNKNOWN = 4 }

## Tipo de SMSG_SERVER_MESSAGE: texto amarillo del sistema, anuncio a todos, aviso de defensa de la zona o salida de un comando.
enum ServerMessageKind { SERVER_MSG_INFO = 0, SERVER_MSG_ANNOUNCE = 1, SERVER_MSG_DEFENSE = 2, SERVER_MSG_COMMAND = 3 }

## Orden a la que responde SMSG_SOCIAL_RESULT (docs/sistemas/15-social-grupos-y-hermandades.md).
enum SocialCommand { SOCIAL_CMD_ADD_FRIEND = 0, SOCIAL_CMD_DEL_FRIEND = 1, SOCIAL_CMD_ADD_IGNORE = 2, SOCIAL_CMD_DEL_IGNORE = 3, SOCIAL_CMD_APPEAR_OFFLINE = 4, SOCIAL_CMD_GROUP_INVITE = 5, SOCIAL_CMD_GROUP_ACCEPT = 6, SOCIAL_CMD_GROUP_DECLINE = 7, SOCIAL_CMD_GROUP_UNINVITE = 8, SOCIAL_CMD_GROUP_LEAVE = 9, SOCIAL_CMD_GROUP_SET_LEADER = 10, SOCIAL_CMD_GROUP_SET_LOOT = 11, SOCIAL_CMD_GUILD_CREATE = 12, SOCIAL_CMD_GUILD_INVITE = 13, SOCIAL_CMD_GUILD_ACCEPT = 14, SOCIAL_CMD_GUILD_DECLINE = 15, SOCIAL_CMD_GUILD_ROSTER = 16, SOCIAL_CMD_GUILD_LEAVE = 17, SOCIAL_CMD_GUILD_REMOVE = 18, SOCIAL_CMD_GUILD_MOTD = 19, SOCIAL_CMD_GUILD_RANKS = 20, SOCIAL_CMD_GUILD_PROMOTE = 21, SOCIAL_CMD_GUILD_DEMOTE = 22, SOCIAL_CMD_GUILD_SET_LEADER = 23 }

## Resultado de una orden social (docs/sistemas/15-social-grupos-y-hermandades.md). NOT_FOUND y NOT_AVAILABLE no distinguen 'no existe', 'desconectado', 'otra facción' ni 'te ignora' (R2, R13, R32).
enum SocialResult { SOCIAL_OK = 0, SOCIAL_NOT_FOUND = 1, SOCIAL_SELF = 2, SOCIAL_LIST_FULL = 3, SOCIAL_ALREADY = 4, SOCIAL_NOT_IN_LIST = 5, SOCIAL_NOT_AVAILABLE = 6, SOCIAL_ALREADY_IN_GROUP = 7, SOCIAL_GROUP_FULL = 8, SOCIAL_NOT_LEADER = 9, SOCIAL_INVITE_PENDING = 10, SOCIAL_NO_INVITE = 11, SOCIAL_THROTTLED = 12, SOCIAL_NOT_IN_GROUP = 13, SOCIAL_NO_PERMISSION = 14, SOCIAL_ALREADY_IN_GUILD = 15, SOCIAL_GUILD_FULL = 16, SOCIAL_RANK_TOO_HIGH = 17, SOCIAL_NAME_INVALID = 18, SOCIAL_NAME_TAKEN = 19, SOCIAL_COOLDOWN = 20, SOCIAL_NOT_IN_GUILD = 21, SOCIAL_NOT_ENOUGH_MONEY = 22, SOCIAL_LEVEL_TOO_LOW = 23, SOCIAL_INVALID = 24, SOCIAL_IS_GUILD_MASTER = 25 }

## Qué cambia en SMSG_FRIEND_STATUS (R5, R7).
enum FriendStatus { FRIEND_ONLINE = 0, FRIEND_OFFLINE = 1, FRIEND_ADDED = 2, FRIEND_REMOVED = 3 }

## Modo de botín del grupo (R20).
enum LootMethod { LOOT_FREE = 0, LOOT_ROUND_ROBIN = 1, LOOT_MASTER = 2, LOOT_NEED_GREED = 3 }

## Qué hace CMSG_GUILD_RANKS (R30, R31).
enum GuildRankAction { GUILD_RANK_EDIT = 0, GUILD_RANK_ADD = 1, GUILD_RANK_DELETE = 2 }

## Aviso a los miembros conectados en SMSG_GUILD_EVENT.
enum GuildEvent { GUILD_EVENT_JOINED = 0, GUILD_EVENT_LEFT = 1, GUILD_EVENT_REMOVED = 2, GUILD_EVENT_PROMOTED = 3, GUILD_EVENT_DEMOTED = 4, GUILD_EVENT_LEADER = 5, GUILD_EVENT_MOTD = 6, GUILD_EVENT_RANKS = 7, GUILD_EVENT_ONLINE = 8, GUILD_EVENT_OFFLINE = 9 }

## Signo sobre la cabeza de un PNJ para un personaje (16, R7).
enum QuestGiverStatus { QUESTGIVER_NONE = 0, QUESTGIVER_AVAILABLE_LOW_LEVEL = 1, QUESTGIVER_INCOMPLETE = 2, QUESTGIVER_AVAILABLE = 3, QUESTGIVER_REWARD_READY = 4 }

## Estado de una misión en el diario (16, character_quest.status).
enum QuestState { QUEST_INCOMPLETE = 0, QUEST_COMPLETE = 1, QUEST_FAILED = 2 }

## Respuesta del servidor a aceptar, entregar o abandonar una misión (16, R6-R27).
enum QuestResult { QUEST_RESULT_ACCEPTED = 0, QUEST_RESULT_LOG_FULL = 1, QUEST_RESULT_NOT_ELIGIBLE = 2, QUEST_RESULT_TOO_FAR = 3, QUEST_RESULT_ALREADY_HAS = 4, QUEST_RESULT_ALREADY_DONE = 5, QUEST_RESULT_NOT_COMPLETE = 6, QUEST_RESULT_INVALID_CHOICE = 7, QUEST_RESULT_INVENTORY_FULL = 8, QUEST_RESULT_BRECHA_LIMIT = 9, QUEST_RESULT_UNKNOWN_QUEST = 10, QUEST_RESULT_ABANDONED = 11, QUEST_RESULT_FAILED = 12 }

## Motivo de SMSG_QUESTUPDATE_FAILED (16, R19 y R31).
enum QuestFailReason { QUEST_FAIL_TIMEOUT = 0, QUEST_FAIL_ESCORT_DIED = 1, QUEST_FAIL_DIED = 2, QUEST_FAIL_CYCLE_ENDED = 3 }

## Tipo de objetivo de misión (16, quest_objective.type). En la v0.1: matar, recoger, explorar una región y hablar con un PNJ.
enum QuestObjectiveType { OBJECTIVE_KILL = 0, OBJECTIVE_COLLECT = 1, OBJECTIVE_EXPLORE = 2, OBJECTIVE_TALK = 3 }

## Resultado de CMSG_USE_HEARTHSTONE (17, R18-R20). seconds: canalización (CASTING) o reutilización restante (COOLDOWN).
enum HearthstoneResult { HEARTH_CASTING = 0, HEARTH_INTERRUPTED = 1, HEARTH_COOLDOWN = 2, HEARTH_NOT_ALLOWED = 3, HEARTH_DONE = 4 }

## Por qué el servidor recoloca al personaje en SMSG_TELEPORT.
enum TeleportCause { TELEPORT_HEARTHSTONE = 0, TELEPORT_TAXI_ARRIVAL = 1, TELEPORT_SERVER = 2, TELEPORT_SHIP_CROSSING = 3, TELEPORT_SHIP_ARRIVAL = 4 }

## Resultado de CMSG_SHIP_BOARD y de lo que pasa después con el pasaje (17, R26-R27). seconds: lo que falta para zarpar (SHIP_PASSAGE) o para llegar (SHIP_DEPARTED).
enum ShipResult { SHIP_PASSAGE = 0, SHIP_DEPARTED = 1, SHIP_MISSED = 2, SHIP_NOT_A_CAPTAIN = 3, SHIP_TOO_FAR = 4, SHIP_UNKNOWN_ROUTE = 5, SHIP_NOT_ALLOWED = 6 }

## Resultado de CMSG_ACTIVATE_TAXI (17, casas de postas). Ningún rechazo cobra.
enum TaxiResult { TAXI_OK = 0, TAXI_TOO_FAR = 1, TAXI_NOT_A_MASTER = 2, TAXI_UNKNOWN_NODE = 3, TAXI_NO_ROUTE = 4, TAXI_NOT_ENOUGH_MONEY = 5, TAXI_NOT_ALLOWED = 6 }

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

## Categoría de un ticket de ayuda (19-gm-y-moderacion.md R18). AUTO_REPORT solo lo usa el servidor.
enum GmTicketCategory { TICKET_CAT_STUCK = 0, TICKET_CAT_BUG = 1, TICKET_CAT_HARASSMENT = 2, TICKET_CAT_CHEATING = 3, TICKET_CAT_ACCOUNT = 4, TICKET_CAT_CHILD_SAFETY = 5, TICKET_CAT_OTHER = 6, TICKET_CAT_AUTO_REPORT = 7 }

## Respuesta a las peticiones de ticket del jugador (R18-R22).
enum GmTicketResult { GMTICKET_OK = 0, GMTICKET_ALREADY_OPEN = 1, GMTICKET_DAILY_LIMIT = 2, GMTICKET_INVALID_TEXT = 3, GMTICKET_INVALID_CATEGORY = 4, GMTICKET_NOT_FOUND = 5 }

## Estado de un ticket (R21).
enum GmTicketStatus { TICKET_STATUS_OPEN = 0, TICKET_STATUS_ASSIGNED = 1, TICKET_STATUS_ANSWERED = 2, TICKET_STATUS_ESCALATED = 3, TICKET_STATUS_CLOSED = 4 }

## Categoría de un reporte de jugador (fuera del chat; los del chat van por CMSG_CHAT_REPORT de 14).
enum ReportCategory { REPORT_CAT_OFFENSIVE_NAME = 0, REPORT_CAT_CHEATING = 1, REPORT_CAT_HARASSMENT = 2, REPORT_CAT_BOT = 3, REPORT_CAT_CHILD_SAFETY = 4, REPORT_CAT_OTHER = 5 }

## Respuesta a CMSG_REPORT_PLAYER.
enum ReportResult { REPORT_RECEIVED = 0, REPORT_INVALID_TARGET = 1, REPORT_ALREADY_REPORTED = 2, REPORT_THROTTLED = 3, REPORT_INVALID_CATEGORY = 4 }

## Resultado de un comando de GM (SMSG_GM_COMMAND_RESULT). Un comando sin permiso responde UNKNOWN, igual que uno que no existe (R4).
enum GmCommandResult { GM_COMMAND_OK = 0, GM_COMMAND_UNKNOWN = 1, GM_COMMAND_FAILED = 2 }

## Tipo de SMSG_GM_MESSAGE: anuncio a todo el reino, aviso al jugador, alerta para el equipo, aviso de teletransporte o de que un GM respondió.
enum GmMessageKind { GM_MESSAGE_ANNOUNCEMENT = 0, GM_MESSAGE_WARNING = 1, GM_MESSAGE_STAFF_ALERT = 2, GM_MESSAGE_INFO = 3 }

## Tipo de sanción (SMSG_SANCTION_NOTICE).
enum SanctionKindWire { SANCTION_WARNING = 0, SANCTION_MUTE = 1, SANCTION_SUSPENSION = 2, SANCTION_BAN = 3, SANCTION_KICK = 4 }

## Resultado de CMSG_SET_TITLE (20-progresion-extra.md, R11).
enum TitleResult { TITLE_OK = 0, TITLE_NOT_OWNED = 1, TITLE_RATE_LIMITED = 2 }

## Clasificaciones de la temporada (20-progresion-extra.md, R16).
enum LeaderboardBoard { BOARD_SEASON_HONOR = 0, BOARD_BATTLES_WON = 1, BOARD_ACHIEVEMENT_POINTS = 2, BOARD_REGIONS_DISCOVERED = 3 }

## Resultado de CMSG_LEADERBOARD_QUERY.
enum LeaderboardResult { LEADERBOARD_OK = 0, LEADERBOARD_UNKNOWN_BOARD = 1, LEADERBOARD_BAD_PAGE = 2, LEADERBOARD_RATE_LIMITED = 3, LEADERBOARD_NO_SEASON = 4 }

## Estadísticas por personaje que cuenta el servidor (SMSG_STATISTICS).
enum StatisticId { STAT_CREATURES_KILLED = 0, STAT_DEATHS = 1, STAT_QUESTS_COMPLETED = 2, STAT_REGIONS_DISCOVERED = 3, STAT_ITEMS_CRAFTED = 4, STAT_RESOURCES_GATHERED = 5, STAT_BATTLES_PARTICIPATED = 6, STAT_BATTLES_WON = 7, STAT_BRECHAS_FLIPPED = 8, STAT_HONORABLE_KILLS = 9, STAT_ACHIEVEMENT_POINTS = 10, STAT_HONOR_EARNED = 11 }

## Por qué no se puede entrar en una mazmorra.
enum DungeonResult { DUNGEON_OK = 0, DUNGEON_TOO_FAR = 1, DUNGEON_LEVEL_TOO_LOW = 2, DUNGEON_FULL = 3, DUNGEON_IN_COMBAT = 4, DUNGEON_DEAD = 5, DUNGEON_TOO_MANY = 6, DUNGEON_NOT_AVAILABLE = 7 }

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
const SMSG_GROUND_ZONE := 0x0815  # worldserver
const SMSG_GROUND_ZONE_REMOVED := 0x0816  # worldserver
const SMSG_ENCOUNTER := 0x0817  # worldserver
const CMSG_ITEM_QUERY := 0x0900  # worldserver
const SMSG_ITEM_QUERY_RESPONSE := 0x0901  # worldserver
const SMSG_ITEM_INSTANCE_DATA := 0x0902  # worldserver
const SMSG_DURABILITY_UPDATE := 0x0903  # worldserver
const CMSG_USE_ITEM := 0x0904  # worldserver
const SMSG_USE_ITEM_RESULT := 0x0905  # worldserver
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
const CMSG_LOOT := 0x0C00  # worldserver
const SMSG_LOOT_RESPONSE := 0x0C01  # worldserver
const CMSG_AUTOSTORE_LOOT_ITEM := 0x0C02  # worldserver
const CMSG_LOOT_MONEY := 0x0C03  # worldserver
const CMSG_LOOT_RELEASE := 0x0C04  # worldserver
const SMSG_LOOT_REMOVED := 0x0C05  # worldserver
const SMSG_LOOT_RELEASE := 0x0C06  # worldserver
const SMSG_LOOT_MONEY_CLEARED := 0x0C07  # worldserver
const SMSG_LOOT_MONEY_NOTIFY := 0x0C08  # worldserver
const SMSG_LOOT_ACTION_FAILED := 0x0C09  # worldserver
const CMSG_AUTOLOOT_ALL := 0x0C0A  # worldserver
const SMSG_LOOT_AVAILABLE := 0x0C0B  # worldserver
const SMSG_LOOT_PENDING := 0x0C0C  # worldserver
const SMSG_LOOT_START_ROLL := 0x0C0D  # worldserver
const CMSG_LOOT_ROLL := 0x0C0E  # worldserver
const SMSG_LOOT_ROLL := 0x0C0F  # worldserver
const SMSG_LOOT_ROLL_WON := 0x0C10  # worldserver
const SMSG_LOOT_ALL_PASSED := 0x0C11  # worldserver
const CMSG_LOOT_MASTER_GIVE := 0x0C12  # worldserver
const SMSG_LOOT_MASTER_LIST := 0x0C13  # worldserver
const CMSG_LEARN_PROFESSION := 0x0D01  # worldserver
const SMSG_LEARN_PROFESSION_RESULT := 0x0D02  # worldserver
const CMSG_UNLEARN_PROFESSION := 0x0D03  # worldserver
const CMSG_LEARN_RECIPE := 0x0D04  # worldserver
const SMSG_LEARN_RECIPE_RESULT := 0x0D05  # worldserver
const SMSG_PROFESSIONS := 0x0D06  # worldserver
const SMSG_SKILL_UPDATE := 0x0D07  # worldserver
const CMSG_GATHER := 0x0D10  # worldserver
const SMSG_GATHER_START := 0x0D11  # worldserver
const SMSG_GATHER_RESULT := 0x0D12  # worldserver
const CMSG_CRAFT := 0x0D20  # worldserver
const SMSG_CRAFT_START := 0x0D21  # worldserver
const SMSG_CRAFT_RESULT := 0x0D22  # worldserver
const CMSG_CRAFT_CANCEL := 0x0D23  # worldserver
const CMSG_MESSAGECHAT := 0x0E00  # worldserver
const SMSG_MESSAGECHAT := 0x0E01  # worldserver
const SMSG_CHAT_PLAYER_NOT_AVAILABLE := 0x0E02  # worldserver
const CMSG_JOIN_CHANNEL := 0x0E03  # worldserver
const CMSG_LEAVE_CHANNEL := 0x0E04  # worldserver
const SMSG_CHANNEL_NOTIFY := 0x0E05  # worldserver
const SMSG_CHAT_RESTRICTED := 0x0E06  # worldserver
const SMSG_SERVER_MESSAGE := 0x0E07  # worldserver
const SMSG_FRIEND_LIST := 0x0F01  # worldserver
const CMSG_ADD_FRIEND := 0x0F02  # worldserver
const CMSG_DEL_FRIEND := 0x0F03  # worldserver
const SMSG_FRIEND_STATUS := 0x0F04  # worldserver
const CMSG_ADD_IGNORE := 0x0F05  # worldserver
const CMSG_DEL_IGNORE := 0x0F06  # worldserver
const CMSG_SET_APPEAR_OFFLINE := 0x0F07  # worldserver
const SMSG_APPEAR_OFFLINE := 0x0F08  # worldserver
const CMSG_GROUP_INVITE := 0x0F10  # worldserver
const SMSG_GROUP_INVITE := 0x0F11  # worldserver
const CMSG_GROUP_ACCEPT := 0x0F12  # worldserver
const CMSG_GROUP_DECLINE := 0x0F13  # worldserver
const CMSG_GROUP_UNINVITE := 0x0F14  # worldserver
const CMSG_GROUP_LEAVE := 0x0F15  # worldserver
const CMSG_GROUP_SET_LEADER := 0x0F16  # worldserver
const CMSG_GROUP_SET_LOOT := 0x0F17  # worldserver
const SMSG_GROUP_LIST := 0x0F18  # worldserver
const CMSG_GUILD_CREATE := 0x0F20  # worldserver
const CMSG_GUILD_INVITE := 0x0F21  # worldserver
const SMSG_GUILD_INVITE := 0x0F22  # worldserver
const CMSG_GUILD_ACCEPT := 0x0F23  # worldserver
const CMSG_GUILD_DECLINE := 0x0F24  # worldserver
const CMSG_GUILD_ROSTER := 0x0F25  # worldserver
const SMSG_GUILD_ROSTER := 0x0F26  # worldserver
const CMSG_GUILD_LEAVE := 0x0F27  # worldserver
const CMSG_GUILD_REMOVE := 0x0F28  # worldserver
const CMSG_GUILD_MOTD := 0x0F29  # worldserver
const CMSG_GUILD_RANKS := 0x0F2A  # worldserver
const CMSG_GUILD_PROMOTE := 0x0F2B  # worldserver
const CMSG_GUILD_DEMOTE := 0x0F2C  # worldserver
const CMSG_GUILD_SET_LEADER := 0x0F2D  # worldserver
const SMSG_GUILD_EVENT := 0x0F2E  # worldserver
const SMSG_SOCIAL_RESULT := 0x0F30  # worldserver
const CMSG_QUESTGIVER_STATUS_QUERY := 0x1001  # worldserver
const SMSG_QUESTGIVER_STATUS := 0x1002  # worldserver
const CMSG_QUESTGIVER_HELLO := 0x1003  # worldserver
const SMSG_QUESTGIVER_QUEST_LIST := 0x1004  # worldserver
const CMSG_QUESTGIVER_QUERY_QUEST := 0x1005  # worldserver
const SMSG_QUEST_DETAILS := 0x1006  # worldserver
const CMSG_QUESTGIVER_ACCEPT_QUEST := 0x1007  # worldserver
const SMSG_QUEST_RESULT := 0x1008  # worldserver
const SMSG_QUESTUPDATE_PROGRESS := 0x1009  # worldserver
const SMSG_QUESTUPDATE_COMPLETE := 0x100A  # worldserver
const SMSG_QUESTUPDATE_FAILED := 0x100B  # worldserver
const CMSG_QUESTGIVER_COMPLETE_QUEST := 0x100C  # worldserver
const SMSG_QUESTGIVER_OFFER_REWARD := 0x100D  # worldserver
const CMSG_QUESTGIVER_CHOOSE_REWARD := 0x100E  # worldserver
const SMSG_QUEST_REWARD := 0x100F  # worldserver
const CMSG_QUESTLOG_REMOVE_QUEST := 0x1010  # worldserver
const SMSG_QUEST_LOG := 0x1011  # worldserver
const SMSG_REPUTATION_LIST := 0x1020  # worldserver
const SMSG_REPUTATION_UPDATE := 0x1021  # worldserver
const CMSG_SET_WATCHED_FACTION := 0x1022  # worldserver
const SMSG_QUEST_AREAS := 0x1023  # worldserver
const SMSG_ZONE_CHANGED := 0x1101  # worldserver
const SMSG_EXPLORATION := 0x1102  # worldserver
const CMSG_BINDER_ACTIVATE := 0x1103  # worldserver
const SMSG_BIND_POINT := 0x1104  # worldserver
const CMSG_USE_HEARTHSTONE := 0x1105  # worldserver
const SMSG_HEARTHSTONE_RESULT := 0x1106  # worldserver
const SMSG_TELEPORT := 0x1107  # worldserver
const CMSG_TAXI_NODES := 0x1108  # worldserver
const SMSG_TAXI_NODES := 0x1109  # worldserver
const CMSG_ACTIVATE_TAXI := 0x110A  # worldserver
const SMSG_TAXI_RESULT := 0x110B  # worldserver
const SMSG_TAXI_NODE_DISCOVERED := 0x110C  # worldserver
const SMSG_MAP_PLACES := 0x110D  # worldserver
const CMSG_SHIP_ROUTES := 0x110E  # worldserver
const SMSG_SHIP_ROUTES := 0x110F  # worldserver
const CMSG_SHIP_BOARD := 0x1110  # worldserver
const SMSG_SHIP_RESULT := 0x1111  # worldserver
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
const SMSG_CHRONICLE_OPT_IN := 0x120C  # worldserver
const CMSG_GMTICKET_CREATE := 0x1300  # worldserver
const SMSG_GMTICKET_RESULT := 0x1301  # worldserver
const CMSG_GMTICKET_UPDATE_TEXT := 0x1302  # worldserver
const CMSG_GMTICKET_DELETE := 0x1303  # worldserver
const CMSG_GMTICKET_GET := 0x1304  # worldserver
const SMSG_GMTICKET_STATUS := 0x1305  # worldserver
const SMSG_GMTICKET_RESPONSE := 0x1306  # worldserver
const CMSG_GMTICKET_NEED_MORE_HELP := 0x1307  # worldserver
const CMSG_REPORT_PLAYER := 0x1310  # worldserver
const SMSG_REPORT_RESULT := 0x1311  # worldserver
const SMSG_GM_MESSAGE := 0x1320  # worldserver
const SMSG_GM_COMMAND_RESULT := 0x1321  # worldserver
const SMSG_SANCTION_NOTICE := 0x1322  # worldserver
const SMSG_FROZEN_STATE := 0x1323  # worldserver
const SMSG_GM_SUMMON_REQUEST := 0x1324  # worldserver
const CMSG_GM_SUMMON_RESPONSE := 0x1325  # worldserver
const CMSG_ACHIEVEMENT_LIST_QUERY := 0x1401  # worldserver
const SMSG_ALL_ACHIEVEMENTS := 0x1402  # worldserver
const SMSG_CRITERIA_UPDATE := 0x1403  # worldserver
const SMSG_ACHIEVEMENT_EARNED := 0x1404  # worldserver
const CMSG_SET_TITLE := 0x1405  # worldserver
const SMSG_SET_TITLE_RESULT := 0x1406  # worldserver
const SMSG_TITLE_CHANGED := 0x1407  # worldserver
const SMSG_KNOWN_TITLES := 0x1408  # worldserver
const SMSG_TITLE_EARNED := 0x1409  # worldserver
const SMSG_TITLE_LOST := 0x140A  # worldserver
const CMSG_LEADERBOARD_QUERY := 0x140B  # worldserver
const SMSG_LEADERBOARD := 0x140C  # worldserver
const CMSG_SET_PRIVACY := 0x140D  # worldserver
const SMSG_PRIVACY := 0x140E  # worldserver
const CMSG_STATISTICS_QUERY := 0x140F  # worldserver
const SMSG_STATISTICS := 0x1410  # worldserver
const SMSG_DUNGEON_OFFER := 0x1901  # worldserver
const CMSG_DUNGEON_ENTER := 0x1902  # worldserver
const CMSG_DUNGEON_LEAVE := 0x1903  # worldserver
const CMSG_DUNGEON_RESET := 0x1904  # worldserver
const SMSG_DUNGEON_RESULT := 0x1905  # worldserver
const SMSG_DUNGEON_STATE := 0x1906  # worldserver
const CMSG_ENCRYPTION_START := 0x2301  # worldserver
const SMSG_ENCRYPTION_READY := 0x2302  # worldserver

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
	SMSG_GROUND_ZONE: "SMSG_GROUND_ZONE",
	SMSG_GROUND_ZONE_REMOVED: "SMSG_GROUND_ZONE_REMOVED",
	SMSG_ENCOUNTER: "SMSG_ENCOUNTER",
	CMSG_ITEM_QUERY: "CMSG_ITEM_QUERY",
	SMSG_ITEM_QUERY_RESPONSE: "SMSG_ITEM_QUERY_RESPONSE",
	SMSG_ITEM_INSTANCE_DATA: "SMSG_ITEM_INSTANCE_DATA",
	SMSG_DURABILITY_UPDATE: "SMSG_DURABILITY_UPDATE",
	CMSG_USE_ITEM: "CMSG_USE_ITEM",
	SMSG_USE_ITEM_RESULT: "SMSG_USE_ITEM_RESULT",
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
	CMSG_LOOT: "CMSG_LOOT",
	SMSG_LOOT_RESPONSE: "SMSG_LOOT_RESPONSE",
	CMSG_AUTOSTORE_LOOT_ITEM: "CMSG_AUTOSTORE_LOOT_ITEM",
	CMSG_LOOT_MONEY: "CMSG_LOOT_MONEY",
	CMSG_LOOT_RELEASE: "CMSG_LOOT_RELEASE",
	SMSG_LOOT_REMOVED: "SMSG_LOOT_REMOVED",
	SMSG_LOOT_RELEASE: "SMSG_LOOT_RELEASE",
	SMSG_LOOT_MONEY_CLEARED: "SMSG_LOOT_MONEY_CLEARED",
	SMSG_LOOT_MONEY_NOTIFY: "SMSG_LOOT_MONEY_NOTIFY",
	SMSG_LOOT_ACTION_FAILED: "SMSG_LOOT_ACTION_FAILED",
	CMSG_AUTOLOOT_ALL: "CMSG_AUTOLOOT_ALL",
	SMSG_LOOT_AVAILABLE: "SMSG_LOOT_AVAILABLE",
	SMSG_LOOT_PENDING: "SMSG_LOOT_PENDING",
	SMSG_LOOT_START_ROLL: "SMSG_LOOT_START_ROLL",
	CMSG_LOOT_ROLL: "CMSG_LOOT_ROLL",
	SMSG_LOOT_ROLL: "SMSG_LOOT_ROLL",
	SMSG_LOOT_ROLL_WON: "SMSG_LOOT_ROLL_WON",
	SMSG_LOOT_ALL_PASSED: "SMSG_LOOT_ALL_PASSED",
	CMSG_LOOT_MASTER_GIVE: "CMSG_LOOT_MASTER_GIVE",
	SMSG_LOOT_MASTER_LIST: "SMSG_LOOT_MASTER_LIST",
	CMSG_LEARN_PROFESSION: "CMSG_LEARN_PROFESSION",
	SMSG_LEARN_PROFESSION_RESULT: "SMSG_LEARN_PROFESSION_RESULT",
	CMSG_UNLEARN_PROFESSION: "CMSG_UNLEARN_PROFESSION",
	CMSG_LEARN_RECIPE: "CMSG_LEARN_RECIPE",
	SMSG_LEARN_RECIPE_RESULT: "SMSG_LEARN_RECIPE_RESULT",
	SMSG_PROFESSIONS: "SMSG_PROFESSIONS",
	SMSG_SKILL_UPDATE: "SMSG_SKILL_UPDATE",
	CMSG_GATHER: "CMSG_GATHER",
	SMSG_GATHER_START: "SMSG_GATHER_START",
	SMSG_GATHER_RESULT: "SMSG_GATHER_RESULT",
	CMSG_CRAFT: "CMSG_CRAFT",
	SMSG_CRAFT_START: "SMSG_CRAFT_START",
	SMSG_CRAFT_RESULT: "SMSG_CRAFT_RESULT",
	CMSG_CRAFT_CANCEL: "CMSG_CRAFT_CANCEL",
	CMSG_MESSAGECHAT: "CMSG_MESSAGECHAT",
	SMSG_MESSAGECHAT: "SMSG_MESSAGECHAT",
	SMSG_CHAT_PLAYER_NOT_AVAILABLE: "SMSG_CHAT_PLAYER_NOT_AVAILABLE",
	CMSG_JOIN_CHANNEL: "CMSG_JOIN_CHANNEL",
	CMSG_LEAVE_CHANNEL: "CMSG_LEAVE_CHANNEL",
	SMSG_CHANNEL_NOTIFY: "SMSG_CHANNEL_NOTIFY",
	SMSG_CHAT_RESTRICTED: "SMSG_CHAT_RESTRICTED",
	SMSG_SERVER_MESSAGE: "SMSG_SERVER_MESSAGE",
	SMSG_FRIEND_LIST: "SMSG_FRIEND_LIST",
	CMSG_ADD_FRIEND: "CMSG_ADD_FRIEND",
	CMSG_DEL_FRIEND: "CMSG_DEL_FRIEND",
	SMSG_FRIEND_STATUS: "SMSG_FRIEND_STATUS",
	CMSG_ADD_IGNORE: "CMSG_ADD_IGNORE",
	CMSG_DEL_IGNORE: "CMSG_DEL_IGNORE",
	CMSG_SET_APPEAR_OFFLINE: "CMSG_SET_APPEAR_OFFLINE",
	SMSG_APPEAR_OFFLINE: "SMSG_APPEAR_OFFLINE",
	CMSG_GROUP_INVITE: "CMSG_GROUP_INVITE",
	SMSG_GROUP_INVITE: "SMSG_GROUP_INVITE",
	CMSG_GROUP_ACCEPT: "CMSG_GROUP_ACCEPT",
	CMSG_GROUP_DECLINE: "CMSG_GROUP_DECLINE",
	CMSG_GROUP_UNINVITE: "CMSG_GROUP_UNINVITE",
	CMSG_GROUP_LEAVE: "CMSG_GROUP_LEAVE",
	CMSG_GROUP_SET_LEADER: "CMSG_GROUP_SET_LEADER",
	CMSG_GROUP_SET_LOOT: "CMSG_GROUP_SET_LOOT",
	SMSG_GROUP_LIST: "SMSG_GROUP_LIST",
	CMSG_GUILD_CREATE: "CMSG_GUILD_CREATE",
	CMSG_GUILD_INVITE: "CMSG_GUILD_INVITE",
	SMSG_GUILD_INVITE: "SMSG_GUILD_INVITE",
	CMSG_GUILD_ACCEPT: "CMSG_GUILD_ACCEPT",
	CMSG_GUILD_DECLINE: "CMSG_GUILD_DECLINE",
	CMSG_GUILD_ROSTER: "CMSG_GUILD_ROSTER",
	SMSG_GUILD_ROSTER: "SMSG_GUILD_ROSTER",
	CMSG_GUILD_LEAVE: "CMSG_GUILD_LEAVE",
	CMSG_GUILD_REMOVE: "CMSG_GUILD_REMOVE",
	CMSG_GUILD_MOTD: "CMSG_GUILD_MOTD",
	CMSG_GUILD_RANKS: "CMSG_GUILD_RANKS",
	CMSG_GUILD_PROMOTE: "CMSG_GUILD_PROMOTE",
	CMSG_GUILD_DEMOTE: "CMSG_GUILD_DEMOTE",
	CMSG_GUILD_SET_LEADER: "CMSG_GUILD_SET_LEADER",
	SMSG_GUILD_EVENT: "SMSG_GUILD_EVENT",
	SMSG_SOCIAL_RESULT: "SMSG_SOCIAL_RESULT",
	CMSG_QUESTGIVER_STATUS_QUERY: "CMSG_QUESTGIVER_STATUS_QUERY",
	SMSG_QUESTGIVER_STATUS: "SMSG_QUESTGIVER_STATUS",
	CMSG_QUESTGIVER_HELLO: "CMSG_QUESTGIVER_HELLO",
	SMSG_QUESTGIVER_QUEST_LIST: "SMSG_QUESTGIVER_QUEST_LIST",
	CMSG_QUESTGIVER_QUERY_QUEST: "CMSG_QUESTGIVER_QUERY_QUEST",
	SMSG_QUEST_DETAILS: "SMSG_QUEST_DETAILS",
	CMSG_QUESTGIVER_ACCEPT_QUEST: "CMSG_QUESTGIVER_ACCEPT_QUEST",
	SMSG_QUEST_RESULT: "SMSG_QUEST_RESULT",
	SMSG_QUESTUPDATE_PROGRESS: "SMSG_QUESTUPDATE_PROGRESS",
	SMSG_QUESTUPDATE_COMPLETE: "SMSG_QUESTUPDATE_COMPLETE",
	SMSG_QUESTUPDATE_FAILED: "SMSG_QUESTUPDATE_FAILED",
	CMSG_QUESTGIVER_COMPLETE_QUEST: "CMSG_QUESTGIVER_COMPLETE_QUEST",
	SMSG_QUESTGIVER_OFFER_REWARD: "SMSG_QUESTGIVER_OFFER_REWARD",
	CMSG_QUESTGIVER_CHOOSE_REWARD: "CMSG_QUESTGIVER_CHOOSE_REWARD",
	SMSG_QUEST_REWARD: "SMSG_QUEST_REWARD",
	CMSG_QUESTLOG_REMOVE_QUEST: "CMSG_QUESTLOG_REMOVE_QUEST",
	SMSG_QUEST_LOG: "SMSG_QUEST_LOG",
	SMSG_REPUTATION_LIST: "SMSG_REPUTATION_LIST",
	SMSG_REPUTATION_UPDATE: "SMSG_REPUTATION_UPDATE",
	CMSG_SET_WATCHED_FACTION: "CMSG_SET_WATCHED_FACTION",
	SMSG_QUEST_AREAS: "SMSG_QUEST_AREAS",
	SMSG_ZONE_CHANGED: "SMSG_ZONE_CHANGED",
	SMSG_EXPLORATION: "SMSG_EXPLORATION",
	CMSG_BINDER_ACTIVATE: "CMSG_BINDER_ACTIVATE",
	SMSG_BIND_POINT: "SMSG_BIND_POINT",
	CMSG_USE_HEARTHSTONE: "CMSG_USE_HEARTHSTONE",
	SMSG_HEARTHSTONE_RESULT: "SMSG_HEARTHSTONE_RESULT",
	SMSG_TELEPORT: "SMSG_TELEPORT",
	CMSG_TAXI_NODES: "CMSG_TAXI_NODES",
	SMSG_TAXI_NODES: "SMSG_TAXI_NODES",
	CMSG_ACTIVATE_TAXI: "CMSG_ACTIVATE_TAXI",
	SMSG_TAXI_RESULT: "SMSG_TAXI_RESULT",
	SMSG_TAXI_NODE_DISCOVERED: "SMSG_TAXI_NODE_DISCOVERED",
	SMSG_MAP_PLACES: "SMSG_MAP_PLACES",
	CMSG_SHIP_ROUTES: "CMSG_SHIP_ROUTES",
	SMSG_SHIP_ROUTES: "SMSG_SHIP_ROUTES",
	CMSG_SHIP_BOARD: "CMSG_SHIP_BOARD",
	SMSG_SHIP_RESULT: "SMSG_SHIP_RESULT",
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
	SMSG_CHRONICLE_OPT_IN: "SMSG_CHRONICLE_OPT_IN",
	CMSG_GMTICKET_CREATE: "CMSG_GMTICKET_CREATE",
	SMSG_GMTICKET_RESULT: "SMSG_GMTICKET_RESULT",
	CMSG_GMTICKET_UPDATE_TEXT: "CMSG_GMTICKET_UPDATE_TEXT",
	CMSG_GMTICKET_DELETE: "CMSG_GMTICKET_DELETE",
	CMSG_GMTICKET_GET: "CMSG_GMTICKET_GET",
	SMSG_GMTICKET_STATUS: "SMSG_GMTICKET_STATUS",
	SMSG_GMTICKET_RESPONSE: "SMSG_GMTICKET_RESPONSE",
	CMSG_GMTICKET_NEED_MORE_HELP: "CMSG_GMTICKET_NEED_MORE_HELP",
	CMSG_REPORT_PLAYER: "CMSG_REPORT_PLAYER",
	SMSG_REPORT_RESULT: "SMSG_REPORT_RESULT",
	SMSG_GM_MESSAGE: "SMSG_GM_MESSAGE",
	SMSG_GM_COMMAND_RESULT: "SMSG_GM_COMMAND_RESULT",
	SMSG_SANCTION_NOTICE: "SMSG_SANCTION_NOTICE",
	SMSG_FROZEN_STATE: "SMSG_FROZEN_STATE",
	SMSG_GM_SUMMON_REQUEST: "SMSG_GM_SUMMON_REQUEST",
	CMSG_GM_SUMMON_RESPONSE: "CMSG_GM_SUMMON_RESPONSE",
	CMSG_ACHIEVEMENT_LIST_QUERY: "CMSG_ACHIEVEMENT_LIST_QUERY",
	SMSG_ALL_ACHIEVEMENTS: "SMSG_ALL_ACHIEVEMENTS",
	SMSG_CRITERIA_UPDATE: "SMSG_CRITERIA_UPDATE",
	SMSG_ACHIEVEMENT_EARNED: "SMSG_ACHIEVEMENT_EARNED",
	CMSG_SET_TITLE: "CMSG_SET_TITLE",
	SMSG_SET_TITLE_RESULT: "SMSG_SET_TITLE_RESULT",
	SMSG_TITLE_CHANGED: "SMSG_TITLE_CHANGED",
	SMSG_KNOWN_TITLES: "SMSG_KNOWN_TITLES",
	SMSG_TITLE_EARNED: "SMSG_TITLE_EARNED",
	SMSG_TITLE_LOST: "SMSG_TITLE_LOST",
	CMSG_LEADERBOARD_QUERY: "CMSG_LEADERBOARD_QUERY",
	SMSG_LEADERBOARD: "SMSG_LEADERBOARD",
	CMSG_SET_PRIVACY: "CMSG_SET_PRIVACY",
	SMSG_PRIVACY: "SMSG_PRIVACY",
	CMSG_STATISTICS_QUERY: "CMSG_STATISTICS_QUERY",
	SMSG_STATISTICS: "SMSG_STATISTICS",
	SMSG_DUNGEON_OFFER: "SMSG_DUNGEON_OFFER",
	CMSG_DUNGEON_ENTER: "CMSG_DUNGEON_ENTER",
	CMSG_DUNGEON_LEAVE: "CMSG_DUNGEON_LEAVE",
	CMSG_DUNGEON_RESET: "CMSG_DUNGEON_RESET",
	SMSG_DUNGEON_RESULT: "SMSG_DUNGEON_RESULT",
	SMSG_DUNGEON_STATE: "SMSG_DUNGEON_STATE",
	CMSG_ENCRYPTION_START: "CMSG_ENCRYPTION_START",
	SMSG_ENCRYPTION_READY: "SMSG_ENCRYPTION_READY",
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
	SMSG_GROUND_ZONE: STATE_IN_WORLD,
	SMSG_GROUND_ZONE_REMOVED: STATE_IN_WORLD,
	SMSG_ENCOUNTER: STATE_IN_WORLD,
	CMSG_ITEM_QUERY: STATE_IN_WORLD,
	SMSG_ITEM_QUERY_RESPONSE: STATE_IN_WORLD,
	SMSG_ITEM_INSTANCE_DATA: STATE_IN_WORLD,
	SMSG_DURABILITY_UPDATE: STATE_IN_WORLD,
	CMSG_USE_ITEM: STATE_IN_WORLD,
	SMSG_USE_ITEM_RESULT: STATE_IN_WORLD,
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
	CMSG_LOOT: STATE_IN_WORLD,
	SMSG_LOOT_RESPONSE: STATE_IN_WORLD,
	CMSG_AUTOSTORE_LOOT_ITEM: STATE_IN_WORLD,
	CMSG_LOOT_MONEY: STATE_IN_WORLD,
	CMSG_LOOT_RELEASE: STATE_IN_WORLD,
	SMSG_LOOT_REMOVED: STATE_IN_WORLD,
	SMSG_LOOT_RELEASE: STATE_IN_WORLD,
	SMSG_LOOT_MONEY_CLEARED: STATE_IN_WORLD,
	SMSG_LOOT_MONEY_NOTIFY: STATE_IN_WORLD,
	SMSG_LOOT_ACTION_FAILED: STATE_IN_WORLD,
	CMSG_AUTOLOOT_ALL: STATE_IN_WORLD,
	SMSG_LOOT_AVAILABLE: STATE_IN_WORLD,
	SMSG_LOOT_PENDING: STATE_IN_WORLD,
	SMSG_LOOT_START_ROLL: STATE_IN_WORLD,
	CMSG_LOOT_ROLL: STATE_IN_WORLD,
	SMSG_LOOT_ROLL: STATE_IN_WORLD,
	SMSG_LOOT_ROLL_WON: STATE_IN_WORLD,
	SMSG_LOOT_ALL_PASSED: STATE_IN_WORLD,
	CMSG_LOOT_MASTER_GIVE: STATE_IN_WORLD,
	SMSG_LOOT_MASTER_LIST: STATE_IN_WORLD,
	CMSG_LEARN_PROFESSION: STATE_IN_WORLD,
	SMSG_LEARN_PROFESSION_RESULT: STATE_IN_WORLD,
	CMSG_UNLEARN_PROFESSION: STATE_IN_WORLD,
	CMSG_LEARN_RECIPE: STATE_IN_WORLD,
	SMSG_LEARN_RECIPE_RESULT: STATE_IN_WORLD,
	SMSG_PROFESSIONS: STATE_IN_WORLD,
	SMSG_SKILL_UPDATE: STATE_IN_WORLD,
	CMSG_GATHER: STATE_IN_WORLD,
	SMSG_GATHER_START: STATE_IN_WORLD,
	SMSG_GATHER_RESULT: STATE_IN_WORLD,
	CMSG_CRAFT: STATE_IN_WORLD,
	SMSG_CRAFT_START: STATE_IN_WORLD,
	SMSG_CRAFT_RESULT: STATE_IN_WORLD,
	CMSG_CRAFT_CANCEL: STATE_IN_WORLD,
	CMSG_MESSAGECHAT: STATE_IN_WORLD,
	SMSG_MESSAGECHAT: STATE_IN_WORLD,
	SMSG_CHAT_PLAYER_NOT_AVAILABLE: STATE_IN_WORLD,
	CMSG_JOIN_CHANNEL: STATE_IN_WORLD,
	CMSG_LEAVE_CHANNEL: STATE_IN_WORLD,
	SMSG_CHANNEL_NOTIFY: STATE_IN_WORLD,
	SMSG_CHAT_RESTRICTED: STATE_IN_WORLD,
	SMSG_SERVER_MESSAGE: STATE_AUTHENTICATED,
	SMSG_FRIEND_LIST: STATE_IN_WORLD,
	CMSG_ADD_FRIEND: STATE_IN_WORLD,
	CMSG_DEL_FRIEND: STATE_IN_WORLD,
	SMSG_FRIEND_STATUS: STATE_IN_WORLD,
	CMSG_ADD_IGNORE: STATE_IN_WORLD,
	CMSG_DEL_IGNORE: STATE_IN_WORLD,
	CMSG_SET_APPEAR_OFFLINE: STATE_IN_WORLD,
	SMSG_APPEAR_OFFLINE: STATE_IN_WORLD,
	CMSG_GROUP_INVITE: STATE_IN_WORLD,
	SMSG_GROUP_INVITE: STATE_IN_WORLD,
	CMSG_GROUP_ACCEPT: STATE_IN_WORLD,
	CMSG_GROUP_DECLINE: STATE_IN_WORLD,
	CMSG_GROUP_UNINVITE: STATE_IN_WORLD,
	CMSG_GROUP_LEAVE: STATE_IN_WORLD,
	CMSG_GROUP_SET_LEADER: STATE_IN_WORLD,
	CMSG_GROUP_SET_LOOT: STATE_IN_WORLD,
	SMSG_GROUP_LIST: STATE_IN_WORLD,
	CMSG_GUILD_CREATE: STATE_IN_WORLD,
	CMSG_GUILD_INVITE: STATE_IN_WORLD,
	SMSG_GUILD_INVITE: STATE_IN_WORLD,
	CMSG_GUILD_ACCEPT: STATE_IN_WORLD,
	CMSG_GUILD_DECLINE: STATE_IN_WORLD,
	CMSG_GUILD_ROSTER: STATE_IN_WORLD,
	SMSG_GUILD_ROSTER: STATE_IN_WORLD,
	CMSG_GUILD_LEAVE: STATE_IN_WORLD,
	CMSG_GUILD_REMOVE: STATE_IN_WORLD,
	CMSG_GUILD_MOTD: STATE_IN_WORLD,
	CMSG_GUILD_RANKS: STATE_IN_WORLD,
	CMSG_GUILD_PROMOTE: STATE_IN_WORLD,
	CMSG_GUILD_DEMOTE: STATE_IN_WORLD,
	CMSG_GUILD_SET_LEADER: STATE_IN_WORLD,
	SMSG_GUILD_EVENT: STATE_IN_WORLD,
	SMSG_SOCIAL_RESULT: STATE_IN_WORLD,
	CMSG_QUESTGIVER_STATUS_QUERY: STATE_IN_WORLD,
	SMSG_QUESTGIVER_STATUS: STATE_IN_WORLD,
	CMSG_QUESTGIVER_HELLO: STATE_IN_WORLD,
	SMSG_QUESTGIVER_QUEST_LIST: STATE_IN_WORLD,
	CMSG_QUESTGIVER_QUERY_QUEST: STATE_IN_WORLD,
	SMSG_QUEST_DETAILS: STATE_IN_WORLD,
	CMSG_QUESTGIVER_ACCEPT_QUEST: STATE_IN_WORLD,
	SMSG_QUEST_RESULT: STATE_IN_WORLD,
	SMSG_QUESTUPDATE_PROGRESS: STATE_IN_WORLD,
	SMSG_QUESTUPDATE_COMPLETE: STATE_IN_WORLD,
	SMSG_QUESTUPDATE_FAILED: STATE_IN_WORLD,
	CMSG_QUESTGIVER_COMPLETE_QUEST: STATE_IN_WORLD,
	SMSG_QUESTGIVER_OFFER_REWARD: STATE_IN_WORLD,
	CMSG_QUESTGIVER_CHOOSE_REWARD: STATE_IN_WORLD,
	SMSG_QUEST_REWARD: STATE_IN_WORLD,
	CMSG_QUESTLOG_REMOVE_QUEST: STATE_IN_WORLD,
	SMSG_QUEST_LOG: STATE_IN_WORLD,
	SMSG_REPUTATION_LIST: STATE_IN_WORLD,
	SMSG_REPUTATION_UPDATE: STATE_IN_WORLD,
	CMSG_SET_WATCHED_FACTION: STATE_IN_WORLD,
	SMSG_QUEST_AREAS: STATE_IN_WORLD,
	SMSG_ZONE_CHANGED: STATE_IN_WORLD,
	SMSG_EXPLORATION: STATE_IN_WORLD,
	CMSG_BINDER_ACTIVATE: STATE_IN_WORLD,
	SMSG_BIND_POINT: STATE_IN_WORLD,
	CMSG_USE_HEARTHSTONE: STATE_IN_WORLD,
	SMSG_HEARTHSTONE_RESULT: STATE_IN_WORLD,
	SMSG_TELEPORT: STATE_IN_WORLD,
	CMSG_TAXI_NODES: STATE_IN_WORLD,
	SMSG_TAXI_NODES: STATE_IN_WORLD,
	CMSG_ACTIVATE_TAXI: STATE_IN_WORLD,
	SMSG_TAXI_RESULT: STATE_IN_WORLD,
	SMSG_TAXI_NODE_DISCOVERED: STATE_IN_WORLD,
	SMSG_MAP_PLACES: STATE_IN_WORLD,
	CMSG_SHIP_ROUTES: STATE_IN_WORLD,
	SMSG_SHIP_ROUTES: STATE_IN_WORLD,
	CMSG_SHIP_BOARD: STATE_IN_WORLD,
	SMSG_SHIP_RESULT: STATE_IN_WORLD,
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
	SMSG_CHRONICLE_OPT_IN: STATE_IN_WORLD,
	CMSG_GMTICKET_CREATE: STATE_IN_WORLD,
	SMSG_GMTICKET_RESULT: STATE_IN_WORLD,
	CMSG_GMTICKET_UPDATE_TEXT: STATE_IN_WORLD,
	CMSG_GMTICKET_DELETE: STATE_IN_WORLD,
	CMSG_GMTICKET_GET: STATE_IN_WORLD,
	SMSG_GMTICKET_STATUS: STATE_IN_WORLD,
	SMSG_GMTICKET_RESPONSE: STATE_IN_WORLD,
	CMSG_GMTICKET_NEED_MORE_HELP: STATE_IN_WORLD,
	CMSG_REPORT_PLAYER: STATE_IN_WORLD,
	SMSG_REPORT_RESULT: STATE_IN_WORLD,
	SMSG_GM_MESSAGE: STATE_IN_WORLD,
	SMSG_GM_COMMAND_RESULT: STATE_IN_WORLD,
	SMSG_SANCTION_NOTICE: STATE_IN_WORLD,
	SMSG_FROZEN_STATE: STATE_IN_WORLD,
	SMSG_GM_SUMMON_REQUEST: STATE_IN_WORLD,
	CMSG_GM_SUMMON_RESPONSE: STATE_IN_WORLD,
	CMSG_ACHIEVEMENT_LIST_QUERY: STATE_IN_WORLD,
	SMSG_ALL_ACHIEVEMENTS: STATE_IN_WORLD,
	SMSG_CRITERIA_UPDATE: STATE_IN_WORLD,
	SMSG_ACHIEVEMENT_EARNED: STATE_IN_WORLD,
	CMSG_SET_TITLE: STATE_IN_WORLD,
	SMSG_SET_TITLE_RESULT: STATE_IN_WORLD,
	SMSG_TITLE_CHANGED: STATE_IN_WORLD,
	SMSG_KNOWN_TITLES: STATE_IN_WORLD,
	SMSG_TITLE_EARNED: STATE_IN_WORLD,
	SMSG_TITLE_LOST: STATE_IN_WORLD,
	CMSG_LEADERBOARD_QUERY: STATE_IN_WORLD,
	SMSG_LEADERBOARD: STATE_IN_WORLD,
	CMSG_SET_PRIVACY: STATE_IN_WORLD,
	SMSG_PRIVACY: STATE_IN_WORLD,
	CMSG_STATISTICS_QUERY: STATE_IN_WORLD,
	SMSG_STATISTICS: STATE_IN_WORLD,
	SMSG_DUNGEON_OFFER: STATE_IN_WORLD,
	CMSG_DUNGEON_ENTER: STATE_IN_WORLD,
	CMSG_DUNGEON_LEAVE: STATE_IN_WORLD,
	CMSG_DUNGEON_RESET: STATE_IN_WORLD,
	SMSG_DUNGEON_RESULT: STATE_IN_WORLD,
	SMSG_DUNGEON_STATE: STATE_IN_WORLD,
	CMSG_ENCRYPTION_START: STATE_UNAUTHENTICATED,
	SMSG_ENCRYPTION_READY: STATE_UNAUTHENTICATED,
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
	SMSG_GROUND_ZONE: "worldserver",
	SMSG_GROUND_ZONE_REMOVED: "worldserver",
	SMSG_ENCOUNTER: "worldserver",
	CMSG_ITEM_QUERY: "worldserver",
	SMSG_ITEM_QUERY_RESPONSE: "worldserver",
	SMSG_ITEM_INSTANCE_DATA: "worldserver",
	SMSG_DURABILITY_UPDATE: "worldserver",
	CMSG_USE_ITEM: "worldserver",
	SMSG_USE_ITEM_RESULT: "worldserver",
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
	CMSG_LOOT: "worldserver",
	SMSG_LOOT_RESPONSE: "worldserver",
	CMSG_AUTOSTORE_LOOT_ITEM: "worldserver",
	CMSG_LOOT_MONEY: "worldserver",
	CMSG_LOOT_RELEASE: "worldserver",
	SMSG_LOOT_REMOVED: "worldserver",
	SMSG_LOOT_RELEASE: "worldserver",
	SMSG_LOOT_MONEY_CLEARED: "worldserver",
	SMSG_LOOT_MONEY_NOTIFY: "worldserver",
	SMSG_LOOT_ACTION_FAILED: "worldserver",
	CMSG_AUTOLOOT_ALL: "worldserver",
	SMSG_LOOT_AVAILABLE: "worldserver",
	SMSG_LOOT_PENDING: "worldserver",
	SMSG_LOOT_START_ROLL: "worldserver",
	CMSG_LOOT_ROLL: "worldserver",
	SMSG_LOOT_ROLL: "worldserver",
	SMSG_LOOT_ROLL_WON: "worldserver",
	SMSG_LOOT_ALL_PASSED: "worldserver",
	CMSG_LOOT_MASTER_GIVE: "worldserver",
	SMSG_LOOT_MASTER_LIST: "worldserver",
	CMSG_LEARN_PROFESSION: "worldserver",
	SMSG_LEARN_PROFESSION_RESULT: "worldserver",
	CMSG_UNLEARN_PROFESSION: "worldserver",
	CMSG_LEARN_RECIPE: "worldserver",
	SMSG_LEARN_RECIPE_RESULT: "worldserver",
	SMSG_PROFESSIONS: "worldserver",
	SMSG_SKILL_UPDATE: "worldserver",
	CMSG_GATHER: "worldserver",
	SMSG_GATHER_START: "worldserver",
	SMSG_GATHER_RESULT: "worldserver",
	CMSG_CRAFT: "worldserver",
	SMSG_CRAFT_START: "worldserver",
	SMSG_CRAFT_RESULT: "worldserver",
	CMSG_CRAFT_CANCEL: "worldserver",
	CMSG_MESSAGECHAT: "worldserver",
	SMSG_MESSAGECHAT: "worldserver",
	SMSG_CHAT_PLAYER_NOT_AVAILABLE: "worldserver",
	CMSG_JOIN_CHANNEL: "worldserver",
	CMSG_LEAVE_CHANNEL: "worldserver",
	SMSG_CHANNEL_NOTIFY: "worldserver",
	SMSG_CHAT_RESTRICTED: "worldserver",
	SMSG_SERVER_MESSAGE: "worldserver",
	SMSG_FRIEND_LIST: "worldserver",
	CMSG_ADD_FRIEND: "worldserver",
	CMSG_DEL_FRIEND: "worldserver",
	SMSG_FRIEND_STATUS: "worldserver",
	CMSG_ADD_IGNORE: "worldserver",
	CMSG_DEL_IGNORE: "worldserver",
	CMSG_SET_APPEAR_OFFLINE: "worldserver",
	SMSG_APPEAR_OFFLINE: "worldserver",
	CMSG_GROUP_INVITE: "worldserver",
	SMSG_GROUP_INVITE: "worldserver",
	CMSG_GROUP_ACCEPT: "worldserver",
	CMSG_GROUP_DECLINE: "worldserver",
	CMSG_GROUP_UNINVITE: "worldserver",
	CMSG_GROUP_LEAVE: "worldserver",
	CMSG_GROUP_SET_LEADER: "worldserver",
	CMSG_GROUP_SET_LOOT: "worldserver",
	SMSG_GROUP_LIST: "worldserver",
	CMSG_GUILD_CREATE: "worldserver",
	CMSG_GUILD_INVITE: "worldserver",
	SMSG_GUILD_INVITE: "worldserver",
	CMSG_GUILD_ACCEPT: "worldserver",
	CMSG_GUILD_DECLINE: "worldserver",
	CMSG_GUILD_ROSTER: "worldserver",
	SMSG_GUILD_ROSTER: "worldserver",
	CMSG_GUILD_LEAVE: "worldserver",
	CMSG_GUILD_REMOVE: "worldserver",
	CMSG_GUILD_MOTD: "worldserver",
	CMSG_GUILD_RANKS: "worldserver",
	CMSG_GUILD_PROMOTE: "worldserver",
	CMSG_GUILD_DEMOTE: "worldserver",
	CMSG_GUILD_SET_LEADER: "worldserver",
	SMSG_GUILD_EVENT: "worldserver",
	SMSG_SOCIAL_RESULT: "worldserver",
	CMSG_QUESTGIVER_STATUS_QUERY: "worldserver",
	SMSG_QUESTGIVER_STATUS: "worldserver",
	CMSG_QUESTGIVER_HELLO: "worldserver",
	SMSG_QUESTGIVER_QUEST_LIST: "worldserver",
	CMSG_QUESTGIVER_QUERY_QUEST: "worldserver",
	SMSG_QUEST_DETAILS: "worldserver",
	CMSG_QUESTGIVER_ACCEPT_QUEST: "worldserver",
	SMSG_QUEST_RESULT: "worldserver",
	SMSG_QUESTUPDATE_PROGRESS: "worldserver",
	SMSG_QUESTUPDATE_COMPLETE: "worldserver",
	SMSG_QUESTUPDATE_FAILED: "worldserver",
	CMSG_QUESTGIVER_COMPLETE_QUEST: "worldserver",
	SMSG_QUESTGIVER_OFFER_REWARD: "worldserver",
	CMSG_QUESTGIVER_CHOOSE_REWARD: "worldserver",
	SMSG_QUEST_REWARD: "worldserver",
	CMSG_QUESTLOG_REMOVE_QUEST: "worldserver",
	SMSG_QUEST_LOG: "worldserver",
	SMSG_REPUTATION_LIST: "worldserver",
	SMSG_REPUTATION_UPDATE: "worldserver",
	CMSG_SET_WATCHED_FACTION: "worldserver",
	SMSG_QUEST_AREAS: "worldserver",
	SMSG_ZONE_CHANGED: "worldserver",
	SMSG_EXPLORATION: "worldserver",
	CMSG_BINDER_ACTIVATE: "worldserver",
	SMSG_BIND_POINT: "worldserver",
	CMSG_USE_HEARTHSTONE: "worldserver",
	SMSG_HEARTHSTONE_RESULT: "worldserver",
	SMSG_TELEPORT: "worldserver",
	CMSG_TAXI_NODES: "worldserver",
	SMSG_TAXI_NODES: "worldserver",
	CMSG_ACTIVATE_TAXI: "worldserver",
	SMSG_TAXI_RESULT: "worldserver",
	SMSG_TAXI_NODE_DISCOVERED: "worldserver",
	SMSG_MAP_PLACES: "worldserver",
	CMSG_SHIP_ROUTES: "worldserver",
	SMSG_SHIP_ROUTES: "worldserver",
	CMSG_SHIP_BOARD: "worldserver",
	SMSG_SHIP_RESULT: "worldserver",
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
	SMSG_CHRONICLE_OPT_IN: "worldserver",
	CMSG_GMTICKET_CREATE: "worldserver",
	SMSG_GMTICKET_RESULT: "worldserver",
	CMSG_GMTICKET_UPDATE_TEXT: "worldserver",
	CMSG_GMTICKET_DELETE: "worldserver",
	CMSG_GMTICKET_GET: "worldserver",
	SMSG_GMTICKET_STATUS: "worldserver",
	SMSG_GMTICKET_RESPONSE: "worldserver",
	CMSG_GMTICKET_NEED_MORE_HELP: "worldserver",
	CMSG_REPORT_PLAYER: "worldserver",
	SMSG_REPORT_RESULT: "worldserver",
	SMSG_GM_MESSAGE: "worldserver",
	SMSG_GM_COMMAND_RESULT: "worldserver",
	SMSG_SANCTION_NOTICE: "worldserver",
	SMSG_FROZEN_STATE: "worldserver",
	SMSG_GM_SUMMON_REQUEST: "worldserver",
	CMSG_GM_SUMMON_RESPONSE: "worldserver",
	CMSG_ACHIEVEMENT_LIST_QUERY: "worldserver",
	SMSG_ALL_ACHIEVEMENTS: "worldserver",
	SMSG_CRITERIA_UPDATE: "worldserver",
	SMSG_ACHIEVEMENT_EARNED: "worldserver",
	CMSG_SET_TITLE: "worldserver",
	SMSG_SET_TITLE_RESULT: "worldserver",
	SMSG_TITLE_CHANGED: "worldserver",
	SMSG_KNOWN_TITLES: "worldserver",
	SMSG_TITLE_EARNED: "worldserver",
	SMSG_TITLE_LOST: "worldserver",
	CMSG_LEADERBOARD_QUERY: "worldserver",
	SMSG_LEADERBOARD: "worldserver",
	CMSG_SET_PRIVACY: "worldserver",
	SMSG_PRIVACY: "worldserver",
	CMSG_STATISTICS_QUERY: "worldserver",
	SMSG_STATISTICS: "worldserver",
	SMSG_DUNGEON_OFFER: "worldserver",
	CMSG_DUNGEON_ENTER: "worldserver",
	CMSG_DUNGEON_LEAVE: "worldserver",
	CMSG_DUNGEON_RESET: "worldserver",
	SMSG_DUNGEON_RESULT: "worldserver",
	SMSG_DUNGEON_STATE: "worldserver",
	CMSG_ENCRYPTION_START: "worldserver",
	SMSG_ENCRYPTION_READY: "worldserver",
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
	SMSG_OBJECT_CREATE: [["guid", "u64"], ["type", "u8"], ["template_id", "u32"], ["name", "string"], ["level", "u8"], ["faction", "u8"], ["race_id", "u8"], ["class_id", "u8"], ["body_type", "u8"], ["skin_tone", "u8"], ["head", "u8"], ["hair_style", "u8"], ["hair_color", "u8"], ["beard", "u8"], ["x", "f32"], ["y", "f32"], ["facing", "u8"], ["speed", "f32"], ["is_ghost", "u8"]],
	SMSG_OBJECT_DESTROY: [["guid", "u64"]],
	SMSG_MOVE_UPDATE: [["guid", "u64"], ["x", "f32"], ["y", "f32"], ["facing", "u8"], ["moving", "u8"], ["server_tick", "u32"]],
	CMSG_MOVE_INPUT: [["sequence", "u32"], ["direction", "u8"], ["flags", "u8"]],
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
	SMSG_CREATURE_QUERY_RESPONSE: [["entry", "u32"], ["found", "u8"], ["name", "string"], ["subname", "string"], ["creature_type", "u8"], ["family", "string"], ["rank", "u8"], ["sprite_key", "string"], ["combat_radius", "f32"], ["npc_flags", "u32"], ["disposition", "u8"]],
	SMSG_AI_REACTION: [["guid", "u64"], ["reaction", "u8"]],
	CMSG_GOSSIP_HELLO: [["npc_guid", "u64"]],
	SMSG_GOSSIP_MENU: [["npc_guid", "u64"], ["text_key", "string"], ["options", "array", [["index", "u8"], ["action", "u8"], ["text_key", "string"]]]],
	CMSG_GOSSIP_SELECT_OPTION: [["npc_guid", "u64"], ["option_index", "u8"]],
	SMSG_GOSSIP_CLOSE: [["npc_guid", "u64"]],
	SMSG_GOSSIP_FAILED: [["npc_guid", "u64"], ["reason", "u8"]],
	SMSG_GROUND_ZONE: [["zone_id", "u32"], ["caster_guid", "u64"], ["spell_id", "u32"], ["shape", "u8"], ["style", "u8"], ["x", "f32"], ["y", "f32"], ["size_a", "f32"], ["size_b", "f32"], ["angle", "f32"], ["warn_ms", "u32"], ["active_ms", "u32"], ["tiles", "array", [["x", "i32"], ["y", "i32"]]]],
	SMSG_GROUND_ZONE_REMOVED: [["zone_id", "u32"]],
	SMSG_ENCOUNTER: [["boss_guid", "u64"], ["template_id", "u32"], ["state", "u8"], ["phase", "u8"], ["elapsed_ms", "u32"]],
	CMSG_ITEM_QUERY: [["entry", "u32"]],
	SMSG_ITEM_QUERY_RESPONSE: [["entry", "u32"], ["found", "u8"], ["name", "string"], ["description", "string"], ["quality", "u8"], ["item_class", "u8"], ["item_subclass", "u8"], ["inventory_type", "u8"], ["item_level", "u16"], ["required_level", "u8"], ["allowed_classes", "u32"], ["allowed_races", "u32"], ["bonding", "u8"], ["max_stack", "u32"], ["max_count", "u16"], ["unique_equipped", "u8"], ["bag_slots", "u8"], ["buy_price", "u32"], ["sell_price", "u32"], ["armor", "u32"], ["block", "u32"], ["damage_min", "u32"], ["damage_max", "u32"], ["weapon_speed_ms", "u32"], ["max_durability", "u32"], ["stats", "array", [["type", "u8"], ["value", "i32"]]], ["icon_key", "string"], ["display_id", "u32"], ["flags", "u32"]],
	SMSG_ITEM_INSTANCE_DATA: [["item_guid", "u64"], ["entry", "u32"], ["count", "u32"], ["durability", "u32"], ["max_durability", "u32"], ["bound", "u8"], ["charges", "u16"], ["creator_guid", "u64"]],
	SMSG_DURABILITY_UPDATE: [["items", "array", [["item_guid", "u64"], ["durability", "u32"], ["max_durability", "u32"]]]],
	CMSG_USE_ITEM: [["request_id", "u32"], ["container", "u8"], ["slot", "u8"], ["item_guid", "u64"], ["target_guid", "u64"], ["confirm_bind", "u8"]],
	SMSG_USE_ITEM_RESULT: [["request_id", "u32"], ["result", "u8"], ["reason", "u8"]],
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
	CMSG_LOOT: [["target_guid", "u64"]],
	SMSG_LOOT_RESPONSE: [["target_guid", "u64"], ["loot_id", "u32"], ["result", "u8"], ["money", "u32"], ["items", "array", [["loot_slot", "u8"], ["entry", "u32"], ["count", "u32"], ["state", "u8"]]]],
	CMSG_AUTOSTORE_LOOT_ITEM: [["request_id", "u32"], ["loot_id", "u32"], ["loot_slot", "u8"]],
	CMSG_LOOT_MONEY: [["request_id", "u32"], ["loot_id", "u32"]],
	CMSG_LOOT_RELEASE: [["loot_id", "u32"]],
	SMSG_LOOT_REMOVED: [["loot_id", "u32"], ["loot_slot", "u8"]],
	SMSG_LOOT_RELEASE: [["loot_id", "u32"]],
	SMSG_LOOT_MONEY_CLEARED: [["loot_id", "u32"]],
	SMSG_LOOT_MONEY_NOTIFY: [["amount", "u32"], ["shared", "u8"]],
	SMSG_LOOT_ACTION_FAILED: [["request_id", "u32"], ["loot_id", "u32"], ["loot_slot", "u8"], ["result", "u8"]],
	CMSG_AUTOLOOT_ALL: [["loot_id", "u32"]],
	SMSG_LOOT_AVAILABLE: [["target_guid", "u64"], ["lootable", "u8"]],
	SMSG_LOOT_PENDING: [["items", "u32"], ["money", "u32"]],
	SMSG_LOOT_START_ROLL: [["roll_id", "u32"], ["loot_id", "u32"], ["loot_slot", "u8"], ["entry", "u32"], ["count", "u32"], ["timeout_ms", "u32"], ["can_need", "u8"]],
	CMSG_LOOT_ROLL: [["roll_id", "u32"], ["choice", "u8"]],
	SMSG_LOOT_ROLL: [["roll_id", "u32"], ["player_guid", "u64"], ["choice", "u8"], ["number", "u8"]],
	SMSG_LOOT_ROLL_WON: [["roll_id", "u32"], ["winner_guid", "u64"], ["choice", "u8"], ["number", "u8"], ["by_mail", "u8"]],
	SMSG_LOOT_ALL_PASSED: [["roll_id", "u32"]],
	CMSG_LOOT_MASTER_GIVE: [["request_id", "u32"], ["loot_id", "u32"], ["loot_slot", "u8"], ["target_guid", "u64"]],
	SMSG_LOOT_MASTER_LIST: [["loot_id", "u32"], ["threshold", "u8"], ["candidates", "array", [["guid", "u64"]]]],
	CMSG_LEARN_PROFESSION: [["trainer_guid", "u64"], ["profession_id", "u32"]],
	SMSG_LEARN_PROFESSION_RESULT: [["result", "u8"], ["profession_id", "u32"], ["rank", "u8"], ["recipes", "array", [["recipe_id", "u32"]]]],
	CMSG_UNLEARN_PROFESSION: [["profession_id", "u32"], ["confirm", "u8"]],
	CMSG_LEARN_RECIPE: [["trainer_guid", "u64"], ["recipe_id", "u32"]],
	SMSG_LEARN_RECIPE_RESULT: [["result", "u8"], ["recipe_id", "u32"]],
	SMSG_PROFESSIONS: [["vigor", "u16"], ["max_vigor", "u16"], ["professions", "array", [["profession_id", "u32"], ["skill", "u16"], ["max_skill", "u16"], ["rank", "u8"]]], ["recipes", "array", [["recipe_id", "u32"]]]],
	SMSG_SKILL_UPDATE: [["profession_id", "u32"], ["skill", "u16"], ["max_skill", "u16"], ["rank", "u8"]],
	CMSG_GATHER: [["node_guid", "u64"]],
	SMSG_GATHER_START: [["node_guid", "u64"], ["cast_ms", "u32"]],
	SMSG_GATHER_RESULT: [["result", "u8"], ["node_guid", "u64"], ["items", "array", [["item_id", "u32"], ["count", "u32"]]], ["vigor", "u16"]],
	CMSG_CRAFT: [["recipe_id", "u32"], ["count", "u8"]],
	SMSG_CRAFT_START: [["recipe_id", "u32"], ["cast_ms", "u32"], ["remaining", "u8"]],
	SMSG_CRAFT_RESULT: [["result", "u8"], ["recipe_id", "u32"], ["item_id", "u32"], ["count", "u32"], ["skill_after", "u16"]],
	CMSG_CRAFT_CANCEL: [],
	CMSG_MESSAGECHAT: [["chat_type", "u8"], ["target_name", "string"], ["channel_id", "u32"], ["text", "string"]],
	SMSG_MESSAGECHAT: [["message_id", "u64"], ["chat_type", "u8"], ["channel_id", "u32"], ["sender_guid", "u64"], ["sender_name", "string"], ["sender_flags", "u8"], ["language_garbled", "u8"], ["text", "string"]],
	SMSG_CHAT_PLAYER_NOT_AVAILABLE: [["target_name", "string"]],
	CMSG_JOIN_CHANNEL: [["channel_id", "u32"]],
	CMSG_LEAVE_CHANNEL: [["channel_id", "u32"]],
	SMSG_CHANNEL_NOTIFY: [["notify", "u8"], ["channel_id", "u32"], ["zone_id", "u32"]],
	SMSG_CHAT_RESTRICTED: [["reason", "u8"], ["seconds_left", "u32"]],
	SMSG_SERVER_MESSAGE: [["kind", "u8"], ["text", "string"]],
	SMSG_FRIEND_LIST: [["friends", "array", [["guid", "u64"], ["name", "string"], ["mutual", "u8"], ["online", "u8"], ["level", "u8"], ["class_id", "u8"], ["zone_id", "u32"], ["note", "string"]]], ["ignores", "array", [["guid", "u64"], ["name", "string"]]]],
	CMSG_ADD_FRIEND: [["name", "string"], ["note", "string"]],
	CMSG_DEL_FRIEND: [["guid", "u64"]],
	SMSG_FRIEND_STATUS: [["status", "u8"], ["guid", "u64"], ["name", "string"], ["mutual", "u8"], ["online", "u8"], ["level", "u8"], ["class_id", "u8"], ["zone_id", "u32"]],
	CMSG_ADD_IGNORE: [["name", "string"]],
	CMSG_DEL_IGNORE: [["guid", "u64"]],
	CMSG_SET_APPEAR_OFFLINE: [["enabled", "u8"]],
	SMSG_APPEAR_OFFLINE: [["enabled", "u8"]],
	CMSG_GROUP_INVITE: [["name", "string"]],
	SMSG_GROUP_INVITE: [["inviter_name", "string"], ["expires_in_s", "u16"]],
	CMSG_GROUP_ACCEPT: [],
	CMSG_GROUP_DECLINE: [],
	CMSG_GROUP_UNINVITE: [["guid", "u64"]],
	CMSG_GROUP_LEAVE: [],
	CMSG_GROUP_SET_LEADER: [["guid", "u64"]],
	CMSG_GROUP_SET_LOOT: [["method", "u8"], ["threshold", "u8"], ["master_guid", "u64"]],
	SMSG_GROUP_LIST: [["group_id", "u32"], ["leader_guid", "u64"], ["loot_method", "u8"], ["loot_threshold", "u8"], ["master_guid", "u64"], ["members", "array", [["guid", "u64"], ["name", "string"], ["online", "u8"], ["level", "u8"], ["class_id", "u8"]]]],
	CMSG_GUILD_CREATE: [["name", "string"]],
	CMSG_GUILD_INVITE: [["name", "string"]],
	SMSG_GUILD_INVITE: [["inviter_name", "string"], ["guild_name", "string"], ["expires_in_s", "u16"]],
	CMSG_GUILD_ACCEPT: [],
	CMSG_GUILD_DECLINE: [],
	CMSG_GUILD_ROSTER: [],
	SMSG_GUILD_ROSTER: [["guild_id", "u32"], ["name", "string"], ["motd", "string"], ["ranks", "array", [["rank_id", "u8"], ["name", "string"], ["rights", "u32"]]], ["members", "array", [["guid", "u64"], ["name", "string"], ["rank_id", "u8"], ["level", "u8"], ["class_id", "u8"], ["online", "u8"], ["zone_id", "u32"], ["days_offline", "u16"]]]],
	CMSG_GUILD_LEAVE: [],
	CMSG_GUILD_REMOVE: [["guid", "u64"]],
	CMSG_GUILD_MOTD: [["text", "string"]],
	CMSG_GUILD_RANKS: [["action", "u8"], ["rank_id", "u8"], ["name", "string"], ["rights", "u32"]],
	CMSG_GUILD_PROMOTE: [["guid", "u64"]],
	CMSG_GUILD_DEMOTE: [["guid", "u64"]],
	CMSG_GUILD_SET_LEADER: [["guid", "u64"]],
	SMSG_GUILD_EVENT: [["event", "u8"], ["name", "string"], ["target_name", "string"], ["rank_id", "u8"]],
	SMSG_SOCIAL_RESULT: [["command", "u8"], ["result", "u8"], ["name", "string"]],
	CMSG_QUESTGIVER_STATUS_QUERY: [["npc_guid", "u64"]],
	SMSG_QUESTGIVER_STATUS: [["npc_guid", "u64"], ["status", "u8"]],
	CMSG_QUESTGIVER_HELLO: [["npc_guid", "u64"]],
	SMSG_QUESTGIVER_QUEST_LIST: [["npc_guid", "u64"], ["greeting", "string"], ["quests", "array", [["quest_id", "u32"], ["title", "string"], ["status", "u8"]]]],
	CMSG_QUESTGIVER_QUERY_QUEST: [["npc_guid", "u64"], ["quest_id", "u32"]],
	SMSG_QUEST_DETAILS: [["npc_guid", "u64"], ["quest_id", "u32"], ["quest_level", "u8"], ["title", "string"], ["details", "string"], ["objectives_text", "string"], ["objectives", "array", [["type", "u8"], ["target", "u32"], ["count", "u16"], ["text", "string"]]], ["reward_xp", "u32"], ["reward_money", "u32"], ["reward_items", "array", [["choice", "u8"], ["item_id", "u32"], ["count", "u32"]]], ["reward_reputation", "array", [["faction_id", "u32"], ["value", "i32"]]]],
	CMSG_QUESTGIVER_ACCEPT_QUEST: [["npc_guid", "u64"], ["quest_id", "u32"]],
	SMSG_QUEST_RESULT: [["quest_id", "u32"], ["result", "u8"], ["slot", "u8"]],
	SMSG_QUESTUPDATE_PROGRESS: [["quest_id", "u32"], ["index", "u8"], ["current", "u16"], ["required", "u16"]],
	SMSG_QUESTUPDATE_COMPLETE: [["quest_id", "u32"]],
	SMSG_QUESTUPDATE_FAILED: [["quest_id", "u32"], ["reason", "u8"]],
	CMSG_QUESTGIVER_COMPLETE_QUEST: [["npc_guid", "u64"], ["quest_id", "u32"]],
	SMSG_QUESTGIVER_OFFER_REWARD: [["npc_guid", "u64"], ["quest_id", "u32"], ["completion_text", "string"], ["reward_xp", "u32"], ["reward_money", "u32"], ["reward_items", "array", [["choice", "u8"], ["item_id", "u32"], ["count", "u32"]]], ["reward_reputation", "array", [["faction_id", "u32"], ["value", "i32"]]]],
	CMSG_QUESTGIVER_CHOOSE_REWARD: [["npc_guid", "u64"], ["quest_id", "u32"], ["choice_index", "u8"]],
	SMSG_QUEST_REWARD: [["quest_id", "u32"], ["xp", "u32"], ["money", "u32"], ["items", "array", [["item_id", "u32"], ["count", "u32"]]], ["next_quest_id", "u32"]],
	CMSG_QUESTLOG_REMOVE_QUEST: [["slot", "u8"]],
	SMSG_QUEST_LOG: [["max_entries", "u8"], ["entries", "array", [["slot", "u8"], ["quest_id", "u32"], ["title", "string"], ["state", "u8"], ["seconds_left", "u32"], ["progress0", "u16"], ["progress1", "u16"], ["progress2", "u16"], ["progress3", "u16"]]]],
	SMSG_REPUTATION_LIST: [["watched_faction_id", "u32"], ["factions", "array", [["faction_id", "u32"], ["standing", "i32"], ["flags", "u8"]]]],
	SMSG_REPUTATION_UPDATE: [["faction_id", "u32"], ["standing", "i32"], ["delta", "i32"]],
	CMSG_SET_WATCHED_FACTION: [["faction_id", "u32"]],
	SMSG_QUEST_AREAS: [["quest_id", "u32"], ["areas", "array", [["objective", "u8"], ["map_id", "u32"], ["x", "f32"], ["y", "f32"], ["radius", "f32"]]]],
	SMSG_ZONE_CHANGED: [["zone_id", "u32"], ["name", "string"], ["min_level", "u8"], ["max_level", "u8"], ["owner", "u8"], ["sanctuary", "u8"], ["rest_area", "u8"], ["pvp", "u8"]],
	SMSG_EXPLORATION: [["region_id", "u32"], ["zone_id", "u32"], ["name", "string"]],
	CMSG_BINDER_ACTIVATE: [["npc_guid", "u64"]],
	SMSG_BIND_POINT: [["zone_id", "u32"], ["name", "string"], ["map_id", "u32"], ["x", "f32"], ["y", "f32"]],
	CMSG_USE_HEARTHSTONE: [],
	SMSG_HEARTHSTONE_RESULT: [["result", "u8"], ["seconds", "u32"]],
	SMSG_TELEPORT: [["map_id", "u32"], ["x", "f32"], ["y", "f32"], ["facing", "u8"], ["cause", "u8"]],
	CMSG_TAXI_NODES: [["npc_guid", "u64"]],
	SMSG_TAXI_NODES: [["current_node", "u32"], ["destinations", "array", [["node_id", "u32"], ["name", "string"], ["price", "u32"], ["duration_s", "u32"]]]],
	CMSG_ACTIVATE_TAXI: [["npc_guid", "u64"], ["dest_node", "u32"]],
	SMSG_TAXI_RESULT: [["result", "u8"], ["dest_node", "u32"], ["duration_s", "u32"]],
	SMSG_TAXI_NODE_DISCOVERED: [["node_id", "u32"], ["name", "string"]],
	SMSG_MAP_PLACES: [["more", "u8"], ["places", "array", [["poi_id", "u32"], ["kind", "u8"], ["zone_id", "u32"], ["name", "string"], ["x", "f32"], ["y", "f32"]]]],
	CMSG_SHIP_ROUTES: [["npc_guid", "u64"]],
	SMSG_SHIP_ROUTES: [["routes", "array", [["route_id", "u32"], ["name", "string"], ["zone", "string"], ["min_level", "u8"], ["max_level", "u8"], ["departs_in_s", "u32"], ["duration_s", "u32"]]]],
	CMSG_SHIP_BOARD: [["npc_guid", "u64"], ["route_id", "u32"]],
	SMSG_SHIP_RESULT: [["result", "u8"], ["route_id", "u32"], ["seconds", "u32"]],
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
	SMSG_CHRONICLE_OPT_IN: [["enabled", "u8"]],
	CMSG_GMTICKET_CREATE: [["category", "u8"], ["text", "string"]],
	SMSG_GMTICKET_RESULT: [["result", "u8"], ["ticket_id", "u32"]],
	CMSG_GMTICKET_UPDATE_TEXT: [["text", "string"]],
	CMSG_GMTICKET_DELETE: [],
	CMSG_GMTICKET_GET: [],
	SMSG_GMTICKET_STATUS: [["has_ticket", "u8"], ["ticket_id", "u32"], ["status", "u8"], ["category", "u8"], ["position_in_queue", "u16"], ["created_at", "u64"]],
	SMSG_GMTICKET_RESPONSE: [["ticket_id", "u32"], ["response", "string"]],
	CMSG_GMTICKET_NEED_MORE_HELP: [["ticket_id", "u32"]],
	CMSG_REPORT_PLAYER: [["target_guid", "u64"], ["category", "u8"], ["comment", "string"]],
	SMSG_REPORT_RESULT: [["result", "u8"]],
	SMSG_GM_MESSAGE: [["kind", "u8"], ["text", "string"]],
	SMSG_GM_COMMAND_RESULT: [["command", "string"], ["result", "u8"], ["text", "string"]],
	SMSG_SANCTION_NOTICE: [["kind", "u8"], ["player_reason", "string"], ["ends_at", "u64"]],
	SMSG_FROZEN_STATE: [["frozen", "u8"]],
	SMSG_GM_SUMMON_REQUEST: [["gm_name", "string"], ["expires_in_s", "u16"]],
	CMSG_GM_SUMMON_RESPONSE: [["accept", "u8"]],
	CMSG_ACHIEVEMENT_LIST_QUERY: [["character_guid", "u64"]],
	SMSG_ALL_ACHIEVEMENTS: [["character_guid", "u64"], ["total_points", "u32"], ["final", "u8"], ["achievements", "array", [["achievement_id", "u32"], ["earned_at", "u64"]]]],
	SMSG_CRITERIA_UPDATE: [["criteria", "array", [["criteria_id", "u32"], ["counter", "u32"]]]],
	SMSG_ACHIEVEMENT_EARNED: [["character_guid", "u64"], ["name", "string"], ["achievement_id", "u32"], ["earned_at", "u64"]],
	CMSG_SET_TITLE: [["title_id", "u32"], ["show_in_chat", "u8"]],
	SMSG_SET_TITLE_RESULT: [["result", "u8"], ["title_id", "u32"]],
	SMSG_TITLE_CHANGED: [["character_guid", "u64"], ["title_id", "u32"], ["show_in_chat", "u8"]],
	SMSG_KNOWN_TITLES: [["active_title", "u32"], ["show_in_chat", "u8"], ["titles", "array", [["title_id", "u32"]]]],
	SMSG_TITLE_EARNED: [["title_id", "u32"]],
	SMSG_TITLE_LOST: [["title_id", "u32"]],
	CMSG_LEADERBOARD_QUERY: [["board", "u8"], ["faction_side", "u8"], ["page", "u8"]],
	SMSG_LEADERBOARD: [["result", "u8"], ["board", "u8"], ["faction_side", "u8"], ["page", "u8"], ["season_id", "u32"], ["computed_at", "u64"], ["own_rank", "u32"], ["own_value", "u32"], ["rows", "array", [["rank", "u32"], ["name", "string"], ["faction_side", "u8"], ["race_id", "u8"], ["class_id", "u8"], ["value", "u32"]]]],
	CMSG_SET_PRIVACY: [["hide_public", "u8"], ["hide_ingame", "u8"]],
	SMSG_PRIVACY: [["hide_public", "u8"], ["hide_ingame", "u8"]],
	CMSG_STATISTICS_QUERY: [],
	SMSG_STATISTICS: [["stats", "array", [["stat", "u8"], ["value", "u32"]]]],
	SMSG_DUNGEON_OFFER: [["dungeon_id", "u32"], ["name", "string"], ["description", "string"], ["min_level", "u8"], ["max_level", "u8"], ["players_inside", "u8"], ["bosses_killed", "u8"], ["bosses_total", "u8"]],
	CMSG_DUNGEON_ENTER: [["dungeon_id", "u32"]],
	CMSG_DUNGEON_LEAVE: [],
	CMSG_DUNGEON_RESET: [["dungeon_id", "u32"]],
	SMSG_DUNGEON_RESULT: [["dungeon_id", "u32"], ["result", "u8"]],
	SMSG_DUNGEON_STATE: [["dungeon_id", "u32"], ["name", "string"], ["group_size", "u8"], ["bosses", "array", [["template_id", "u32"], ["name", "string"], ["killed", "u8"]]]],
	CMSG_ENCRYPTION_START: [["ticket_id", "bytes"], ["proof", "bytes"]],
	SMSG_ENCRYPTION_READY: [],
}


static func name_of(opcode: int) -> String:
	return NAMES.get(opcode, "UNKNOWN_0x%04X" % opcode)


static func is_known(opcode: int) -> bool:
	return NAMES.has(opcode)
