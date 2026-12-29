# Changelog

## 1.0.0 — 29 Dec 2026
- First release: BYOK terminal chatbot for any OpenAI-compatible API,
  zero dependencies (Python stdlib only).
- Interactive REPL + one-shot mode, slash commands
  (/help /clear /system /save /load /export /exit).
- Offline `--demo` mode and `--no-key` local-server mode (Ollama/LM Studio).
- History trimming, retry with backoff, key redaction in errors,
  36 offline self-tests, GitHub Actions CI.
