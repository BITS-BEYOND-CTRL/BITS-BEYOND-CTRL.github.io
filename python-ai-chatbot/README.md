# Python AI Chatbot — Solar

[![Python AI Chatbot](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/actions/workflows/python-ai-chatbot.yml/badge.svg?branch=main)](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/actions/workflows/python-ai-chatbot.yml)

A terminal AI chatbot in **pure Python 3.10+ with zero dependencies** —
bring your own key (BYOK). It talks to any OpenAI-compatible
chat-completions API: OpenAI, OpenRouter, Groq, Together, or a local
Ollama / LM Studio server. Your key is read from the environment (or a
hidden prompt) and is **never written to disk, logs or saved chats**.

Built by **Nilesh Bugalia (Ak)**, freelancer from Bikaner, Rajasthan.

![Python AI Chatbot terminal session](docs/screenshot.svg)

## Quick start

```bash
export OPENAI_API_KEY="sk-..."        # YOUR key — never commit it
python3 chatbot.py                    # interactive chat
python3 chatbot.py "Explain recursion in one line"   # one-shot
python3 chatbot.py --demo             # offline demo, no key needed
python3 chatbot.py --self-test        # 39 built-in checks, no network
```

Windows (PowerShell): `$env:OPENAI_API_KEY="sk-..."` then `py chatbot.py`.

No key handy? `--demo` runs the full chat loop with offline echo replies,
so you can try every command before spending a single token.

## Bring your own key, any provider

| Provider | Command |
|---|---|
| OpenAI | `OPENAI_API_KEY=sk-... python3 chatbot.py` |
| OpenRouter | `OPENROUTER_API_KEY=sk-or-... python3 chatbot.py --base-url https://openrouter.ai/api/v1 --model openai/gpt-4o-mini` |
| Groq | `CHATBOT_API_KEY=gsk_... python3 chatbot.py --base-url https://api.groq.com/openai/v1 --model llama-3.3-70b-versatile` |
| Ollama (local, free) | `python3 chatbot.py --no-key --base-url http://localhost:11434/v1 --model llama3.2` |
| LM Studio (local) | `python3 chatbot.py --no-key --base-url http://localhost:1234/v1 --model local-model` |

Key lookup order: `$CHATBOT_API_KEY`, `$OPENAI_API_KEY`,
`$OPENROUTER_API_KEY`, then a hidden prompt (interactive terminals only).
Defaults can also come from `$CHATBOT_MODEL` / `$CHATBOT_BASE_URL`.
See [.env.example](.env.example) — copy the names, never commit real keys.

## Chat commands

| Command | What it does |
|---|---|
| `/help` | Show commands |
| `/clear` | Forget history, keep the system prompt |
| `/system <text>` | New system prompt (clears history) |
| `/save <file>` | Save chat as JSON — key is never included |
| `/load <file>` | Load a saved chat |
| `/export <file>` | Export the transcript as Markdown |
| `/exit` | Quit (Ctrl-D works too) |

## How it works

- **Stdlib only** — `urllib` for HTTP, `argparse` for the CLI. Nothing to
  `pip install`, ever.
- **History trimming** — oldest turns drop first (message + character
  caps); the system prompt is never dropped.
- **Retries** — 408/429/5xx retry with capped backoff; 401/403/404 fail
  fast with a hint. A failed question is rolled back out of history.
- **Key hygiene** — the key only ever travels in the `Authorization`
  header; it is redacted from every error message and absent from
  `/save` files (covered by tests).
- **Testable core** — the HTTP transport is injected, so the whole client
  is unit-tested offline against a fake transport, including SSE stream
  parsing (`parse_sse`) ready for streaming replies.

## Options

```
python3 chatbot.py --help
  --model NAME        default gpt-4o-mini (or $CHATBOT_MODEL)
  --base-url URL      default https://api.openai.com/v1
  --system TEXT       system prompt
  --temperature 0..2  default 0.7
  --timeout SECONDS   default 60
  --demo              offline demo replies
  --no-key            no Authorization header (local servers)
  --self-test         run the 39 built-in checks
```

## Tests & CI

```bash
python3 chatbot.py --self-test     # or: python3 -m unittest -v
```

39 checks: key lookup, URL validation, redaction, history trimming,
JSON/Markdown round-trips, request shape, retry/rollback behaviour,
SSE parsing, slash commands, demo mode and the REPL loop. CI
(`.github/workflows/python-ai-chatbot.yml` at the repository root) runs
the same self-test on every push touching this project.

## Notes

- Costs are billed by your provider to **your** key — that is the point
  of BYOK. The demo mode and self-tests cost nothing.
- Built by [Nilesh Bugalia](https://bits-beyond-ctrl.github.io/) (Ak),
  Bikaner. MIT licensed.
