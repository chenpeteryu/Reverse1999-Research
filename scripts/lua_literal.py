"""Minimal parser for decompiled Lua data table literals; never executes Lua."""
import re

_NUM_RE = re.compile(r"[+-]?(?:(?:\d+\.\d*|\.\d+|\d+)(?:[eE][+-]?\d+)?|0[xX][0-9a-fA-F]+)")
_IDENT_RE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
_WS = " \t\r\n\f\v"


class LuaParseError(ValueError):
    pass


class LuaLiteralParser:
    def __init__(self, text):
        self.text = text
        self.n = len(text)
        self.i = 0

    def error(self, message):
        snippet = self.text[max(0, self.i - 60): self.i + 120].replace("\n", "\\n")
        raise LuaParseError(f"{message} at offset {self.i}: {snippet!r}")

    def skip_ws(self):
        s, n = self.text, self.n
        while self.i < n:
            c = s[self.i]
            if c in _WS:
                self.i += 1
            elif s.startswith("--", self.i):
                self.i += 2
                if s.startswith("[", self.i):
                    self._skip_long_bracket_comment()
                else:
                    end = s.find("\n", self.i)
                    self.i = n if end < 0 else end + 1
            else:
                break

    def _skip_long_bracket_comment(self):
        s = self.text
        start = self.i
        m = re.match(r"\[(=*)\[", s[start:])
        if not m:
            end = s.find("\n", start)
            self.i = self.n if end < 0 else end + 1
            return
        close = "]" + m.group(1) + "]"
        end = s.find(close, start + len(m.group(0)))
        self.i = self.n if end < 0 else end + len(close)

    def expect(self, token):
        self.skip_ws()
        if not self.text.startswith(token, self.i):
            self.error(f"expected {token!r}")
        self.i += len(token)

    def parse_return_table(self):
        self.skip_ws()
        m = _IDENT_RE.match(self.text, self.i)
        if not m or m.group(0) != "return":
            self.error("expected return")
        self.i = m.end()
        value = self.parse_value()
        self.skip_ws()
        if self.i != self.n:
            self.error("trailing data")
        return value

    def parse_value(self):
        self.skip_ws()
        if self.i >= self.n:
            self.error("unexpected end")
        c = self.text[self.i]
        if c == "{":
            return self.parse_table()
        if c in "\"'":
            return self.parse_string()
        if c == "[" and self.i + 1 < self.n and self.text[self.i + 1] in "[=":
            return self.parse_long_string()
        if c in "+-" or c.isdigit() or c == ".":
            m = _NUM_RE.match(self.text, self.i)
            if not m:
                self.error("bad number")
            self.i = m.end()
            raw = m.group(0)
            if raw.lower().startswith(("0x", "+0x", "-0x")):
                return int(raw, 16)
            if any(ch in raw for ch in ".eE"):
                return float(raw)
            return int(raw)
        m = _IDENT_RE.match(self.text, self.i)
        if m:
            ident = m.group(0)
            self.i = m.end()
            if ident == "true":
                return True
            if ident == "false":
                return False
            if ident == "nil":
                return None
            self.error(f"unsupported identifier {ident!r}")
        self.error(f"unexpected character {c!r}")

    def parse_string(self):
        quote = self.text[self.i]
        self.i += 1
        out = []
        s, n = self.text, self.n
        while self.i < n:
            c = s[self.i]
            self.i += 1
            if c == quote:
                return "".join(out)
            if c != "\\":
                out.append(c)
                continue
            if self.i >= n:
                self.error("unterminated escape")
            e = s[self.i]
            self.i += 1
            simple = {
                "a": "\a", "b": "\b", "f": "\f", "n": "\n", "r": "\r",
                "t": "\t", "v": "\v", "\\": "\\", '"': '"', "'": "'",
            }
            if e in simple:
                out.append(simple[e])
            elif e == "z":
                while self.i < n and s[self.i] in _WS:
                    self.i += 1
            elif e == "x":
                hx = s[self.i:self.i + 2]
                if len(hx) != 2 or not re.fullmatch(r"[0-9a-fA-F]{2}", hx):
                    self.error("bad hex escape")
                out.append(chr(int(hx, 16)))
                self.i += 2
            elif e == "u" and self.i < n and s[self.i] == "{":
                end = s.find("}", self.i + 1)
                if end < 0:
                    self.error("bad unicode escape")
                out.append(chr(int(s[self.i + 1:end], 16)))
                self.i = end + 1
            elif e.isdigit():
                digits = e
                while len(digits) < 3 and self.i < n and s[self.i].isdigit():
                    digits += s[self.i]
                    self.i += 1
                out.append(chr(int(digits, 10)))
            elif e == "\n":
                out.append("\n")
            elif e == "\r":
                if self.i < n and s[self.i] == "\n":
                    self.i += 1
                out.append("\n")
            else:
                out.append(e)
        self.error("unterminated string")

    def parse_long_string(self):
        m = re.match(r"\[(=*)\[", self.text[self.i:])
        if not m:
            self.error("bad long string")
        close = "]" + m.group(1) + "]"
        start = self.i + len(m.group(0))
        end = self.text.find(close, start)
        if end < 0:
            self.error("unterminated long string")
        self.i = end + len(close)
        value = self.text[start:end]
        if value.startswith("\r\n"):
            value = value[2:]
        elif value.startswith("\n"):
            value = value[1:]
        return value

    def parse_table(self):
        self.expect("{")
        array = []
        mapping = {}
        explicit = False
        while True:
            self.skip_ws()
            if self.i >= self.n:
                self.error("unterminated table")
            if self.text[self.i] == "}":
                self.i += 1
                break
            if self.text[self.i] == "[" and not self.text.startswith("[[", self.i):
                self.i += 1
                key = self.parse_value()
                self.expect("]")
                self.expect("=")
                mapping[key] = self.parse_value()
                explicit = True
            else:
                save = self.i
                m = _IDENT_RE.match(self.text, self.i)
                is_named = False
                if m:
                    self.i = m.end()
                    self.skip_ws()
                    if (
                        self.i < self.n
                        and self.text[self.i] == "="
                        and not self.text.startswith("==", self.i)
                    ):
                        self.i += 1
                        mapping[m.group(1)] = self.parse_value()
                        explicit = True
                        is_named = True
                if not is_named:
                    self.i = save
                    array.append(self.parse_value())
            self.skip_ws()
            if self.i < self.n and self.text[self.i] in ",;":
                self.i += 1
                continue
            if self.i < self.n and self.text[self.i] == "}":
                continue
            self.error("expected ',' or '}'")
        if explicit:
            for index, value in enumerate(array, start=1):
                mapping.setdefault(index, value)
            return mapping
        return array


def parse_return_table_text(text):
    return LuaLiteralParser(text).parse_return_table()
