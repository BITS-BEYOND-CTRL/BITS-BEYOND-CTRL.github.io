#!/usr/bin/env python3
"""Self-tests for chatbot.py — no network, no real API key.

Run:  python3 chatbot.py --self-test     (or: python3 -m unittest -v)
"""

import io
import json
import math
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import chatbot
from chatbot import (
    ChatClient, ChatError, Conversation, DemoClient, ask, error_message,
    find_api_key, handle_command, normalize_base_url, parse_reply, parse_sse,
    redact, repl,
)

SECRET = "sk-test-SECRET-1234567890"


def ok_body(text="Hello!", model="m1"):
    return json.dumps({
        "model": model,
        "choices": [{"message": {"role": "assistant", "content": text}}],
        "usage": {"prompt_tokens": 11, "completion_tokens": 3},
    }).encode()


class FakeTransport:
    """Records calls and replays a scripted list of (status, body)."""

    def __init__(self, script):
        self.script = list(script)
        self.calls = []

    def __call__(self, url, headers, body, timeout):
        self.calls.append((url, headers, json.loads(body), timeout))
        return self.script.pop(0)


class KeyAndUrlTests(unittest.TestCase):
    def test_find_key_prefers_chatbot_var(self):
        env = {"OPENAI_API_KEY": "a", "CHATBOT_API_KEY": "b"}
        self.assertEqual(find_api_key(env), "b")

    def test_find_key_skips_blank(self):
        self.assertEqual(find_api_key({"CHATBOT_API_KEY": "  ",
                                       "OPENAI_API_KEY": "x"}), "x")

    def test_find_key_none(self):
        self.assertEqual(find_api_key({}), "")

    def test_normalize_strips_slashes(self):
        self.assertEqual(normalize_base_url("https://api.openai.com/v1///"),
                         "https://api.openai.com/v1")

    def test_normalize_rejects_bad_scheme(self):
        with self.assertRaises(ChatError):
            normalize_base_url("ftp://example.com")

    def test_redact(self):
        self.assertEqual(redact(f"key {SECRET} leaked", SECRET),
                         "key *** leaked")
        self.assertEqual(redact("nothing", ""), "nothing")


class ConversationTests(unittest.TestCase):
    def test_payload_starts_with_system(self):
        conv = Conversation(system="Be brief.")
        conv.add("user", "hi")
        self.assertEqual(conv.payload()[0],
                         {"role": "system", "content": "Be brief."})
        self.assertEqual(conv.payload()[1]["role"], "user")

    def test_trim_by_message_count_keeps_newest(self):
        conv = Conversation(max_messages=3)
        for i in range(5):
            conv.add("user", f"m{i}")
        self.assertEqual([m.content for m in conv.messages], ["m2", "m3", "m4"])

    def test_trim_by_chars(self):
        conv = Conversation(system="", max_chars=10)
        conv.add("user", "123456")
        conv.add("assistant", "123456")
        self.assertEqual([m.content for m in conv.messages], ["123456"])

    def test_rejects_system_role_add(self):
        with self.assertRaises(ChatError):
            Conversation().add("system", "nope")

    def test_json_round_trip(self):
        conv = Conversation(system="S")
        conv.add("user", "héllo")
        conv.add("assistant", "hi!")
        loaded = Conversation.from_json(conv.to_json())
        self.assertEqual(loaded.system, "S")
        self.assertEqual([m.content for m in loaded.messages], ["héllo", "hi!"])

    def test_json_never_contains_key(self):
        conv = Conversation()
        conv.add("user", "hi")
        self.assertNotIn(SECRET, conv.to_json())

    def test_from_json_rejects_garbage(self):
        for bad in ("not json", "[]", '{"messages": "x"}',
                    '{"messages": [{"role": "hacker", "content": "x"}]}',
                    '{"messages": [123]}'):
            with self.assertRaises(ChatError):
                Conversation.from_json(bad)

    def test_markdown_export(self):
        conv = Conversation(system="S")
        conv.add("user", "q")
        conv.add("assistant", "a")
        md = conv.to_markdown()
        self.assertIn("**You:** q", md)
        self.assertIn("**Assistant:** a", md)


class ClientTests(unittest.TestCase):
    def client(self, script, **kw):
        transport = FakeTransport(script)
        client = ChatClient(api_key=SECRET, transport=transport,
                            sleep=lambda s: None, **kw)
        return client, transport

    def test_chat_success_and_request_shape(self):
        client, transport = self.client([(200, ok_body("Namaste!"))])
        conv = Conversation()
        reply = ask(client, conv, "hello")
        self.assertEqual(reply.text, "Namaste!")
        self.assertEqual(reply.prompt_tokens, 11)
        url, headers, body, _ = transport.calls[0]
        self.assertEqual(url, "https://api.openai.com/v1/chat/completions")
        self.assertEqual(headers["Authorization"], f"Bearer {SECRET}")
        self.assertEqual(body["messages"][-1],
                         {"role": "user", "content": "hello"})
        self.assertEqual(conv.messages[-1].role, "assistant")

    def test_no_key_sends_no_auth_header(self):
        transport = FakeTransport([(200, ok_body())])
        client = ChatClient(api_key="", base_url="http://localhost:11434/v1",
                            transport=transport, sleep=lambda s: None)
        client.chat(Conversation())
        self.assertNotIn("Authorization", transport.calls[0][1])

    def test_retries_on_429_then_succeeds(self):
        client, transport = self.client(
            [(429, b'{"error":{"message":"slow down"}}'), (200, ok_body())])
        self.assertEqual(client.chat(Conversation()).text, "Hello!")
        self.assertEqual(len(transport.calls), 2)

    def test_no_retry_on_401_and_key_redacted(self):
        body = json.dumps(
            {"error": {"message": f"bad key {SECRET}"}}).encode()
        client, transport = self.client([(401, body)])
        with self.assertRaises(ChatError) as ctx:
            client.chat(Conversation())
        self.assertEqual(len(transport.calls), 1)
        self.assertNotIn(SECRET, str(ctx.exception))
        self.assertIn("check your API key", str(ctx.exception))

    def test_gives_up_after_retries(self):
        client, transport = self.client([(500, b"oops")] * 3, max_retries=2)
        with self.assertRaises(ChatError):
            client.chat(Conversation())
        self.assertEqual(len(transport.calls), 3)

    def test_failed_ask_rolls_back_question(self):
        client, _ = self.client([(401, b'{"error":{"message":"no"}}')])
        conv = Conversation()
        with self.assertRaises(ChatError):
            ask(client, conv, "hello?")
        self.assertEqual(conv.messages, [])

    def test_invalid_json_response(self):
        client, _ = self.client([(200, b"<html>")])
        with self.assertRaises(ChatError):
            client.chat(Conversation())

    def test_temperature_validated(self):
        with self.assertRaises(ChatError):
            ChatClient(api_key="k", temperature=9)

    def test_timeout_validated(self):
        for bad in (-1, 0, math.nan, math.inf):
            with self.assertRaises(ChatError):
                ChatClient(api_key="x", timeout=bad)

    def test_failed_ask_restores_trimmed_history(self):
        client, _ = self.client([(401, b'{"error":{"message":"no"}}')])
        conv = Conversation(system="", max_chars=10)
        conv.add("user", "old-q")
        conv.add("assistant", "old-a")
        with self.assertRaises(ChatError):
            ask(client, conv, "x" * 50)  # trims everything, then fails
        self.assertEqual([m.content for m in conv.messages],
                         ["old-q", "old-a"])

    def test_parse_reply_bad_shape(self):
        with self.assertRaises(ChatError):
            parse_reply({"choices": []})

    def test_error_message_plain_text(self):
        self.assertIn("API error 502", error_message(502, b"bad gateway", SECRET))


class SseTests(unittest.TestCase):
    def test_parse_sse_deltas(self):
        lines = [
            'data: {"choices":[{"delta":{"content":"Hel"}}]}',
            "",
            'data: {"choices":[{"delta":{"content":"lo"}}]}',
            "data: [DONE]",
            'data: {"choices":[{"delta":{"content":"ignored"}}]}',
        ]
        self.assertEqual("".join(parse_sse(lines)), "Hello")

    def test_parse_sse_skips_junk(self):
        self.assertEqual(list(parse_sse([": keep-alive", "data: notjson"])), [])


class CommandTests(unittest.TestCase):
    def test_non_command_returns_none(self):
        self.assertIsNone(handle_command("hello", Conversation()))

    def test_help_clear_exit(self):
        conv = Conversation()
        conv.add("user", "x")
        self.assertIn("/save", handle_command("/help", conv))
        handle_command("/clear", conv)
        self.assertEqual(conv.messages, [])
        self.assertEqual(handle_command("/exit", conv), "EXIT")

    def test_system_command(self):
        conv = Conversation()
        conv.add("user", "x")
        handle_command("/system Talk like a pirate", conv)
        self.assertEqual(conv.system, "Talk like a pirate")
        self.assertEqual(conv.messages, [])

    def test_unknown_command(self):
        with self.assertRaises(ChatError):
            handle_command("/dance", Conversation())

    def test_save_load_export_files(self):
        conv = Conversation(system="S")
        conv.add("user", "q")
        with tempfile.TemporaryDirectory() as tmp:
            saved = str(Path(tmp) / "chat.json")
            handle_command(f"/save {saved}", conv)
            other = Conversation()
            handle_command(f"/load {saved}", other)
            self.assertEqual(other.messages[0].content, "q")
            exported = str(Path(tmp) / "chat.md")
            handle_command(f"/export {exported}", conv)
            self.assertIn("**You:** q", Path(exported).read_text())
            nested = str(Path(tmp) / "chats" / "session.json")
            handle_command(f"/save {nested}", conv)
            self.assertTrue(Path(nested).exists())

    def test_save_requires_path(self):
        with self.assertRaises(ChatError):
            handle_command("/save", Conversation())


class DemoAndReplTests(unittest.TestCase):
    def test_demo_echoes_without_key(self):
        conv = Conversation()
        reply = ask(DemoClient(), conv, "ping")
        self.assertIn("ping", reply.text)
        self.assertIn("demo mode", reply.text)

    def test_repl_flow(self):
        inputs = iter(["hello", "/clear", "/exit"])
        printed = []
        code = repl(DemoClient(), Conversation(),
                    input_fn=lambda prompt="": next(inputs),
                    print_fn=printed.append)
        self.assertEqual(code, 0)
        self.assertTrue(any("Assistant:" in line for line in printed))
        self.assertTrue(any("History cleared" in line for line in printed))

    def test_main_demo_one_shot(self):
        self.assertEqual(chatbot.main(["--demo", "hello", "there"]), 0)

    def test_main_no_key_non_tty_errors(self):
        import os
        saved = {k: os.environ.pop(k, None) for k in chatbot.KEY_ENV_VARS}
        try:
            with mock.patch("sys.stdin", io.StringIO()):
                self.assertEqual(chatbot.main(["hello"]), 1)
        finally:
            for key, value in saved.items():
                if value is not None:
                    os.environ[key] = value

    def test_resolve_key_empty_prompt_errors(self):
        import os
        saved = {k: os.environ.pop(k, None) for k in chatbot.KEY_ENV_VARS}
        try:
            args = chatbot.build_parser().parse_args(["hello"])
            tty = io.StringIO()
            tty.isatty = lambda: True
            with mock.patch("sys.stdin", tty):
                with self.assertRaises(ChatError):
                    chatbot.resolve_key(args, input_fn=lambda prompt="": "")
        finally:
            for key, value in saved.items():
                if value is not None:
                    os.environ[key] = value


def run() -> int:
    suite = unittest.defaultTestLoader.loadTestsFromModule(
        __import__(__name__))
    result = unittest.TextTestRunner(verbosity=1).run(suite)
    total = result.testsRun
    passed = total - len(result.failures) - len(result.errors)
    print(f"self-test: {passed}/{total} passed")
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    raise SystemExit(run())
