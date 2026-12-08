-- System 14 · Chat (docs/sistemas/14-chat.md, R40-R41).
-- Moderation log: the only place where chat text is stored. Separate from
-- telemetry, purged after Chat.ModerationLog.RetentionDays (30 by default)
-- unless held by an open report or ticket (hold_until).

CREATE TABLE chat_moderation_log (
    message_id             INTEGER PRIMARY KEY,         -- the same id the clients receive (R36)
    sent_at                INTEGER NOT NULL,            -- unix seconds, UTC
    chat_type              INTEGER NOT NULL,            -- ChatMsgType
    channel_id             INTEGER,                     -- fixed channel, if any
    zone_id                INTEGER,
    sender_character_guid  INTEGER NOT NULL,
    sender_account_id      INTEGER NOT NULL,
    target_character_guid  INTEGER,                     -- whisper recipient
    text_original          TEXT    NOT NULL,            -- after removing control characters
    text_delivered         TEXT,                        -- masked; NULL if blocked
    filter_result          INTEGER NOT NULL,            -- 0 clean, 1 masked, 2 blocked
    recipient_count        INTEGER NOT NULL DEFAULT 0,
    hold_until             INTEGER                      -- set by a report or ticket (R41)
);
CREATE INDEX chat_moderation_log_sent ON chat_moderation_log(sent_at);
CREATE INDEX chat_moderation_log_sender ON chat_moderation_log(sender_account_id, sent_at);
