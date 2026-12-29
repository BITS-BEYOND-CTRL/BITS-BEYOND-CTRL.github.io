#!/usr/bin/env python3
"""Python AI Chatbot — bring your own key (BYOK), zero dependencies.

Talks to any OpenAI-compatible chat-completions API (OpenAI, OpenRouter,
Groq, Together, a local Ollama/LM Studio server, ...) using only the
Python standard library. Your API key is read from the environment (or a
hidden prompt) and is never written to disk, logs or saved chats.

Quick start:
    export OPENAI_API_KEY="sk-..."          # your own key
    python3 chatbot.py                      # interactive chat
    python3 chatbot.py "Explain recursion"  # one-shot
    python3 chatbot.py --demo               # offline demo, no key needed
    python3 chatbot.py --self-test          # run the built-in checks
"""

from __future__ import annotations

import argparse
import getpass
import json
import math
import os
import sys
import time
import urllib.error
import urllib.request
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable, Iterable, Optional

__version__ = "1.0.0"

DEFAULT_BASE_URL = "https://api.openai.com/v1"
DEFAULT_MODEL = "gpt-4o-mini"
DEFAULT_SYSTEM = "You are a helpful, concise assistant."
KEY_ENV_VARS = ("CHATBOT_API_KEY", "OPENAI_API_KEY", "OPENROUTER_API_KEY")
RETRYABLE_STATUS = {408, 429, 500, 502, 503, 504}


class ChatError(Exception):
    """A user-facing error (message is safe to print, key already redacted)."""


def redact(text: str, secret: str) -> str:
    """Remove every occurrence of *secret* from *text*."""
    if secret and len(secret) >= 4:
        return text.replace(secret, "***")
    return text


def find_api_key(env: Optional[dict] = None) -> str:
    """Return the first non-empty key from the known environment variables."""
    env = os.environ if env is None else env
    for name in KEY_ENV_VARS:
        value = (env.get(name) or "").strip()
        if value:
            return value
    return ""


def normalize_base_url(url: str) -> str:
    """Strip trailing slashes and require an http(s) URL."""
    url = (url or "").strip().rstrip("/")
    if not url:
        raise ChatError("Base URL is empty.")
    if not (url.startswith("https://") or url.startswith("http://")):
        raise ChatError(f"Base URL must start with http:// or https://: {url}")
    return url


@dataclass
class Message:
    role: str  # "system" | "user" | "assistant"
    content: str

    def to_dict(self) -> dict:
        return {"role": self.role, "content": self.content}

    @staticmethod
    def from_dict(data: dict) -> "Message":
        if not isinstance(data, dict):
            raise ChatError(f"Invalid message in saved chat: {data!r}")
        role = str(data.get("role", "")).strip()
        if role not in ("system", "user", "assistant"):
            raise ChatError(f"Invalid message role in saved chat: {role!r}")
        return Message(role=role, content=str(data.get("content", "")))


@dataclass
class Conversation:
    """Chat history with a system prompt and a size cap.

    Trimming drops the oldest user/assistant turns first and never drops
    the system prompt, so long chats stay inside model context limits.
    """

    system: str = DEFAULT_SYSTEM
    max_messages: int = 40
    max_chars: int = 60_000
    messages: list = field(default_factory=list)  # list[Message], no system

    def add(self, role: str, content: str) -> None:
        if role not in ("user", "assistant"):
            raise ChatError(f"Cannot add role {role!r} to a conversation.")
        self.messages.append(Message(role, content))
        self.trim()

    def trim(self) -> None:
        while len(self.messages) > self.max_messages:
            self.messages.pop(0)
        while self.messages and self.total_chars() > self.max_chars:
            self.messages.pop(0)

    def total_chars(self) -> int:
        return len(self.system) + sum(len(m.content) for m in self.messages)

    def payload(self) -> list:
        head = [Message("system", self.system)] if self.system else []
        return [m.to_dict() for m in head + self.messages]

    def clear(self) -> None:
        self.messages.clear()

    def to_json(self) -> str:
        return json.dumps(
            {"system": self.system,
             "messages": [m.to_dict() for m in self.messages]},
            indent=2, ensure_ascii=False)

    @staticmethod
    def from_json(text: str) -> "Conversation":
        try:
            data = json.loads(text)
        except json.JSONDecodeError as exc:
            raise ChatError(f"Saved chat is not valid JSON: {exc}") from exc
        if not isinstance(data, dict) or not isinstance(data.get("messages"), list):
            raise ChatError("Saved chat must be an object with a 'messages' list.")
        conv = Conversation(system=str(data.get("system", DEFAULT_SYSTEM)))
        for item in data["messages"]:
            msg = Message.from_dict(item)
            if msg.role != "system":  # system lives in conv.system, not history
                conv.messages.append(msg)
        conv.trim()
        return conv

    def to_markdown(self) -> str:
        lines = ["# Chat transcript", ""]
        if self.system:
            lines += [f"> System: {self.system}", ""]
        for msg in self.messages:
            who = "You" if msg.role == "user" else "Assistant"
            lines += [f"**{who}:** {msg.content}", ""]
        return "\n".join(lines).rstrip() + "\n"


@dataclass
class Reply:
    text: str
    model: str = ""
    prompt_tokens: Optional[int] = None
    completion_tokens: Optional[int] = None


# A transport takes (url, headers, body_bytes, timeout) and returns
# (status, response_bytes). Injecting it keeps the client fully testable.
Transport = Callable[[str, dict, bytes, float], tuple]


def urllib_transport(url: str, headers: dict, body: bytes, timeout: float) -> tuple:
    request = urllib.request.Request(url, data=body, headers=headers, method="POST")
    try:
        with urllib.request.urlopen(request, timeout=timeout) as response:
            return response.status, response.read()
    except urllib.error.HTTPError as exc:  # 4xx/5xx still carry a useful body
        return exc.code, exc.read()
    except urllib.error.URLError as exc:
        raise ChatError(f"Network error reaching {url}: {exc.reason}") from exc
    except TimeoutError as exc:
        raise ChatError(f"Request to {url} timed out after {timeout:g}s.") from exc


def parse_reply(data: dict) -> Reply:
    """Extract the assistant text + usage from a chat-completions response."""
    try:
        choice = data["choices"][0]
        text = choice["message"]["content"]
    except (KeyError, IndexError, TypeError) as exc:
        raise ChatError(f"Unexpected API response shape: {str(data)[:300]}") from exc
    if not isinstance(text, str):
        raise ChatError("API returned a non-text reply.")
    usage = data.get("usage") or {}
    return Reply(
        text=text.strip(),
        model=str(data.get("model", "")),
        prompt_tokens=usage.get("prompt_tokens"),
        completion_tokens=usage.get("completion_tokens"),
    )


def parse_sse(lines: Iterable[str]) -> Iterable[str]:
    """Yield content deltas from a Server-Sent-Events stream."""
    for raw in lines:
        line = raw.strip()
        if not line.startswith("data:"):
            continue
        data = line[len("data:"):].strip()
        if data == "[DONE]":
            return
        try:
            chunk = json.loads(data)
            delta = chunk["choices"][0]["delta"].get("content") or ""
        except (json.JSONDecodeError, KeyError, IndexError, TypeError):
            continue  # keep-alive / partial frames are not fatal
        if delta:
            yield delta


def error_message(status: int, body: bytes, secret: str) -> str:
    text = body.decode("utf-8", "replace").strip()
    detail = ""
    try:
        parsed = json.loads(text)
        detail = str((parsed.get("error") or {}).get("message") or "")
    except (json.JSONDecodeError, AttributeError):
        detail = text[:300]
    hints = {
        401: " (check your API key)",
        403: " (key lacks access to this model?)",
        404: " (check --base-url and --model)",
        429: " (rate limited or out of quota)",
    }
    return redact(f"API error {status}{hints.get(status, '')}: {detail or 'no details'}",
                  secret)


@dataclass
class ChatClient:
    api_key: str
    base_url: str = DEFAULT_BASE_URL
    model: str = DEFAULT_MODEL
    temperature: float = 0.7
    timeout: float = 60.0
    max_retries: int = 2
    transport: Transport = urllib_transport
    sleep: Callable[[float], None] = time.sleep

    def __post_init__(self) -> None:
        self.base_url = normalize_base_url(self.base_url)
        if not self.model.strip():
            raise ChatError("Model name is empty.")
        if not 0.0 <= self.temperature <= 2.0:
            raise ChatError("Temperature must be between 0 and 2.")
        if not math.isfinite(self.timeout) or self.timeout <= 0:
            raise ChatError("Timeout must be a positive number of seconds.")

    def build_body(self, conversation: Conversation, stream: bool = False) -> bytes:
        return json.dumps({
            "model": self.model,
            "messages": conversation.payload(),
            "temperature": self.temperature,
            "stream": stream,
        }).encode("utf-8")

    def headers(self) -> dict:
        headers = {"Content-Type": "application/json"}
        if self.api_key:  # local servers (Ollama/LM Studio) need no key
            headers["Authorization"] = f"Bearer {self.api_key}"
        return headers

    def chat(self, conversation: Conversation) -> Reply:
        url = f"{self.base_url}/chat/completions"
        body = self.build_body(conversation)
        last_error = ""
        for attempt in range(self.max_retries + 1):
            status, raw = self.transport(url, self.headers(), body, self.timeout)
            if status == 200:
                try:
                    return parse_reply(json.loads(raw.decode("utf-8", "replace")))
                except json.JSONDecodeError as exc:
                    raise ChatError("API returned invalid JSON.") from exc
            last_error = error_message(status, raw, self.api_key)
            if status not in RETRYABLE_STATUS or attempt == self.max_retries:
                raise ChatError(last_error)
            self.sleep(min(2 ** attempt, 8))  # 1s, 2s, 4s... capped
        raise ChatError(last_error or "Request failed.")


class DemoClient:
    """Offline stand-in so the app can be tried without any key or network."""

    model = "demo-offline"

    def chat(self, conversation: Conversation) -> Reply:
        last = next((m.content for m in reversed(conversation.messages)
                     if m.role == "user"), "")
        text = (
            f"(demo mode — no API key used) You said: {last!r}. "
            "Set OPENAI_API_KEY to your own key and run without --demo "
            "to chat with a real model."
        )
        return Reply(text=text, model=self.model)


HELP_TEXT = """Commands:
  /help            show this help
  /clear           forget the conversation (keeps the system prompt)
  /system <text>   set a new system prompt and clear history
  /save <file>     save the chat as JSON (never contains your API key)
  /load <file>     load a saved chat
  /export <file>   export the chat as Markdown
  /exit            quit (Ctrl-D also works)"""


def handle_command(line: str, conversation: Conversation) -> Optional[str]:
    """Run a /command. Returns text to print, or None if not a command.

    Raises ChatError for bad usage; returns the sentinel "EXIT" for /exit.
    """
    if not line.startswith("/"):
        return None
    parts = line.split(maxsplit=1)
    command = parts[0].lower()
    arg = parts[1].strip() if len(parts) > 1 else ""
    if command in ("/exit", "/quit"):
        return "EXIT"
    if command == "/help":
        return HELP_TEXT
    if command == "/clear":
        conversation.clear()
        return "History cleared."
    if command == "/system":
        if not arg:
            raise ChatError("Usage: /system <text>")
        conversation.system = arg
        conversation.clear()
        return "System prompt updated, history cleared."
    if command in ("/save", "/export"):
        if not arg:
            raise ChatError(f"Usage: {command} <file>")
        content = conversation.to_json() if command == "/save" \
            else conversation.to_markdown()
        target = Path(arg)
        if target.parent != Path("."):
            target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(content, encoding="utf-8")
        return f"Saved to {arg}"
    if command == "/load":
        if not arg:
            raise ChatError("Usage: /load <file>")
        loaded = Conversation.from_json(Path(arg).read_text(encoding="utf-8"))
        conversation.system = loaded.system
        conversation.messages = loaded.messages
        return f"Loaded {len(loaded.messages)} messages from {arg}"
    raise ChatError(f"Unknown command {command}. Type /help.")


def ask(client, conversation: Conversation, prompt: str) -> Reply:
    previous = list(conversation.messages)
    conversation.add("user", prompt)
    try:
        reply = client.chat(conversation)
    except Exception:
        # Restore exactly: trimming may have evicted older turns (or even
        # the new question), so pop() could fail or lose history.
        conversation.messages = previous
        raise
    conversation.add("assistant", reply.text)
    return reply


def repl(client, conversation: Conversation, input_fn=input,
         print_fn=print) -> int:
    print_fn(f"Python AI Chatbot ({client.model}) — /help for commands, /exit to quit.")
    while True:
        try:
            line = input_fn("You: ").strip()
        except (EOFError, KeyboardInterrupt):
            print_fn("\nBye!")
            return 0
        if not line:
            continue
        try:
            result = handle_command(line, conversation)
            if result == "EXIT":
                print_fn("Bye!")
                return 0
            if result is not None:
                print_fn(result)
                continue
            reply = ask(client, conversation, line)
        except (ChatError, OSError) as exc:
            print_fn(f"Error: {exc}")
            continue
        print_fn(f"Assistant: {reply.text}")
        if reply.prompt_tokens is not None and reply.completion_tokens is not None:
            print_fn(f"  [{reply.prompt_tokens}+{reply.completion_tokens} tokens]")


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="chatbot.py",
        description="AI chatbot with your own API key (BYOK). "
                    "Works with any OpenAI-compatible API.")
    parser.add_argument("prompt", nargs="*", help="one-shot prompt; omit for chat mode")
    parser.add_argument("--model", default=os.environ.get("CHATBOT_MODEL", DEFAULT_MODEL),
                        help=f"model name (default {DEFAULT_MODEL}, or $CHATBOT_MODEL)")
    parser.add_argument("--base-url",
                        default=os.environ.get("CHATBOT_BASE_URL", DEFAULT_BASE_URL),
                        help="API base URL (default OpenAI; point it at OpenRouter, "
                             "Groq, or a local Ollama/LM Studio server)")
    parser.add_argument("--system", default=DEFAULT_SYSTEM, help="system prompt")
    parser.add_argument("--temperature", type=float, default=0.7,
                        help="0 (focused) to 2 (wild), default 0.7")
    parser.add_argument("--timeout", type=float, default=60.0, help="seconds per request")
    parser.add_argument("--demo", action="store_true",
                        help="offline demo replies, no key or network needed")
    parser.add_argument("--no-key", action="store_true",
                        help="send no Authorization header (local servers)")
    parser.add_argument("--self-test", action="store_true", help="run built-in checks")
    parser.add_argument("--version", action="version", version=f"%(prog)s {__version__}")
    return parser


def resolve_key(args, input_fn=getpass.getpass) -> str:
    if args.demo or args.no_key:
        return ""
    key = find_api_key()
    if key:
        return key
    if sys.stdin.isatty():
        key = input_fn("Paste your API key (hidden, not saved): ").strip()
        if not key:
            raise ChatError(
                "No API key entered. Set OPENAI_API_KEY (your own key), "
                "or use --demo / --no-key for a local server.")
        return key
    raise ChatError(
        "No API key found. Set OPENAI_API_KEY (your own key), "
        "or use --demo / --no-key for a local server.")


def main(argv: Optional[list] = None) -> int:
    args = build_parser().parse_args(argv)
    if args.self_test:
        import test_chatbot
        return test_chatbot.run()
    try:
        if args.demo:
            client = DemoClient()
        else:
            client = ChatClient(api_key=resolve_key(args), base_url=args.base_url,
                                model=args.model, temperature=args.temperature,
                                timeout=args.timeout)
        conversation = Conversation(system=args.system)
        prompt = " ".join(args.prompt).strip()
        if prompt:
            print(ask(client, conversation, prompt).text)
            return 0
        return repl(client, conversation)
    except ChatError as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
