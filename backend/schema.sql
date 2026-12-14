-- Reference SQLite schema. It is created automatically at server startup;
-- this file documents the persisted fields and lookup indexes.
PRAGMA foreign_keys = ON;
PRAGMA journal_mode = WAL;

CREATE TABLE news (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  canonical_url TEXT NOT NULL UNIQUE,
  title TEXT NOT NULL,
  category TEXT NOT NULL DEFAULT '',
  summary TEXT NOT NULL DEFAULT '',
  content TEXT NOT NULL DEFAULT '',
  source TEXT NOT NULL DEFAULT '',
  published_at TEXT NOT NULL DEFAULT '',
  image TEXT NOT NULL DEFAULT '',
  url TEXT NOT NULL,
  tags_json TEXT NOT NULL DEFAULT '[]',
  summary_status TEXT NOT NULL DEFAULT 'ready',
  metadata_json TEXT NOT NULL DEFAULT '{}',
  created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
  updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);
CREATE INDEX news_feed_idx ON news(published_at DESC, id DESC);
CREATE INDEX news_category_feed_idx ON news(category, published_at DESC, id DESC);

CREATE TABLE comments (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  news_id INTEGER NOT NULL REFERENCES news(id) ON DELETE CASCADE,
  name TEXT NOT NULL,
  text TEXT NOT NULL,
  created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);
CREATE INDEX comments_article_time_idx ON comments(news_id, id DESC);

CREATE TABLE interactions (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id TEXT NOT NULL,
  news_id INTEGER NOT NULL REFERENCES news(id) ON DELETE CASCADE,
  type TEXT NOT NULL,
  duration_ms INTEGER NOT NULL DEFAULT 0,
  active INTEGER NOT NULL DEFAULT 1,
  created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);
CREATE INDEX interactions_user_article_type_idx ON interactions(user_id, news_id, type, id DESC);
CREATE UNIQUE INDEX interactions_state_unique_idx
  ON interactions(user_id, news_id, type) WHERE type IN ('like', 'bookmark');

CREATE TABLE collector_runs (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  source TEXT NOT NULL,
  status TEXT NOT NULL,
  inserted_count INTEGER NOT NULL DEFAULT 0,
  error TEXT NOT NULL DEFAULT '',
  created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);
