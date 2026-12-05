"""A bounded Lua data reader. It never imports, evaluates or executes Lua."""
from dataclasses import dataclass
import math
import re

class LuaDataError(ValueError):
    pass

@dataclass
class Token:
    kind: str
    value: object
    start: int
    end: int

class Reader:
    def __init__(self, source):
        if len(source.encode('utf-8')) > 16 * 1024 * 1024:
            raise LuaDataError('Filter exceeds the 16 MiB input limit.')
        self.source = source
        self.offset = 0
        self.cached = []
        self.tables = []
        self.duplicates = []
        self.nodes = 0

    def error(self, message, at=None):
        at = self.offset if at is None else at
        raise LuaDataError(f'Line {self.source.count(chr(10), 0, at) + 1}: {message}')

    def long_string(self, at):
        match = re.match(r'\[(=*)\[', self.source[at:])
        if not match:
            return None
        start = at + len(match[0])
        closing = ']' + match[1] + ']'
        end = self.source.find(closing, start)
        if end < 0:
            self.error('Unterminated long string or comment.', at)
        self.offset = end + len(closing)
        value = self.source[start:end]
        if value.startswith('\r\n'):
            value = value[2:]
        elif value.startswith('\n'):
            value = value[1:]
        return Token('string', value, at, self.offset)

    def lex(self):
        s = self.source
        while self.offset < len(s):
            if s[self.offset].isspace():
                self.offset += 1
            elif s.startswith('--', self.offset):
                start = self.offset
                self.offset += 2
                if self.long_string(self.offset) is None:
                    end = s.find('\n', self.offset)
                    self.offset = len(s) if end < 0 else end + 1
                if self.offset <= start:
                    self.error('Invalid comment.')
            else:
                break
        at = self.offset
        if at == len(s):
            return Token('eof', None, at, at)
        ch = s[at]
        if ch == '[':
            long = self.long_string(at)
            if long:
                return long
        if ch in "\"'":
            self.offset += 1
            result = []
            escapes = {'a': '\a', 'b': '\b', 'f': '\f', 'n': '\n', 'r': '\r', 't': '\t', 'v': '\v', '\\': '\\', "'": "'", '"': '"'}
            while self.offset < len(s) and s[self.offset] != ch:
                c = s[self.offset]
                self.offset += 1
                if c in '\r\n':
                    self.error('Unescaped newline in quoted string.', at)
                if c != '\\':
                    result.append(c)
                    continue
                if self.offset == len(s):
                    self.error('Unterminated escape.', at)
                c = s[self.offset]
                self.offset += 1
                if c in escapes:
                    result.append(escapes[c])
                elif c == 'z':
                    while self.offset < len(s) and s[self.offset].isspace():
                        self.offset += 1
                elif c in '\r\n':
                    if c == '\r' and self.offset < len(s) and s[self.offset] == '\n':
                        self.offset += 1
                    result.append('\n')
                elif c == 'x':
                    value = s[self.offset:self.offset + 2]
                    if not re.fullmatch('[0-9a-fA-F]{2}', value):
                        self.error('Invalid hexadecimal string escape.')
                    result.append(bytes([int(value, 16)]))
                    self.offset += 2
                elif c == 'u' and s[self.offset:self.offset + 1] == '{':
                    end = s.find('}', self.offset)
                    value = s[self.offset + 1:end]
                    if end < 0 or not re.fullmatch('[0-9a-fA-F]+', value):
                        self.error('Invalid Unicode string escape.')
                    result.append(chr(int(value, 16)))
                    self.offset = end + 1
                elif c.isascii() and c.isdigit():
                    value = c
                    while len(value) < 3 and self.offset < len(s) and s[self.offset].isascii() and s[self.offset].isdigit():
                        value += s[self.offset]
                        self.offset += 1
                    if int(value) > 255:
                        self.error('Decimal string escape exceeds 255.')
                    result.append(bytes([int(value)]))
                else:
                    self.error(f'Unsupported string escape: \\{c}')
            if self.offset == len(s):
                self.error('Unterminated quoted string.', at)
            self.offset += 1
            decoded=b''.join(x if isinstance(x,bytes) else x.encode('utf-8') for x in result).decode('utf-8')
            return Token('string', decoded, at, self.offset)
        number = re.match(r'[+-]?(?:0[xX][0-9a-fA-F]+|(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?)', s[at:])
        if number:
            self.offset += len(number[0])
            raw = number[0]
            value = int(raw, 16) if 'x' in raw.lower() else float(raw) if any(c in raw for c in '.eE') else int(raw)
            if isinstance(value, float) and not math.isfinite(value):
                self.error('Non-finite number.', at)
            return Token('number', value, at, self.offset)
        word = re.match(r'[A-Za-z_][A-Za-z_0-9]*', s[at:])
        if word:
            self.offset += len(word[0])
            return Token('word', word[0], at, self.offset)
        if ch in '{},;=[]()':
            self.offset += 1
            return Token(ch, ch, at, self.offset)
        self.error('Executable Lua or unsupported syntax; only literal filter tables are supported.', at)

    def peek(self, n=0):
        while len(self.cached) <= n:
            self.cached.append(self.lex())
        return self.cached[n]

    def take(self, kind=None):
        token = self.peek()
        self.cached.pop(0)
        if kind is not None and token.kind != kind:
            self.error(f'Expected {kind}, found {token.kind}.', token.start)
        return token

    def value(self, depth=0):
        self.nodes += 1
        if depth > 128 or self.nodes > 200000:
            self.error('Filter data nesting or size limit exceeded.')
        token = self.take()
        if token.kind in ('string', 'number'):
            return token.value
        if token.kind == 'word':
            if token.value in ('true', 'false', 'nil'):
                return {'true': True, 'false': False, 'nil': None}[token.value]
            if token.value in ('NOT', 'OR'):
                parens = self.peek().kind == '('
                if parens:
                    self.take('(')
                value = self.value(depth + 1)
                if parens:
                    self.take(')')
                return {token.value: value if isinstance(value, list) else [value]}
            self.error('Variables and function calls are not literal filter values.', token.start)
        if token.kind != '{':
            self.error('Expected a literal value.', token.start)
        keyed, array = {}, []
        while self.peek().kind != '}':
            first = self.peek()
            key = None
            if first.kind == 'word' and self.peek(1).kind == '=':
                key = self.take().value
                self.take('=')
            elif first.kind == '[':
                self.take('[')
                key = self.value(depth + 1)
                self.take(']')
                self.take('=')
                if not isinstance(key, (str, int)) or isinstance(key, bool):
                    self.error('Unsupported table key.', first.start)
            value = self.value(depth + 1)
            if key is None:
                if value is None:
                    self.error('Sparse nil arrays cannot be converted safely.', first.start)
                array.append(value)
            else:
                if key in keyed:
                    self.duplicates.append((first.start, str(key)))
                if value is None:
                    keyed.pop(key, None)
                else:
                    keyed[key] = value
            if self.peek().kind == '}':
                break
            if self.take().kind not in (',', ';'):
                self.error('Expected comma or semicolon between fields.')
        end = self.take('}').end
        if keyed and all(isinstance(key, int) and not isinstance(key, bool) for key in keyed):
            for i, value in enumerate(array, 1):
                keyed.setdefault(i, value)
            if sorted(keyed) != list(range(1, len(keyed) + 1)):
                self.error('Sparse indexed arrays cannot be converted safely.', token.start)
            result = [keyed[i] for i in range(1, len(keyed) + 1)]
        elif keyed and array:
            self.error('Mixed named/array tables are unsupported.', token.start)
        else:
            result = keyed if keyed else array
        self.tables.append((token.start, end, result))
        return result

    def root(self):
        first = self.take('word').value
        name = None
        if first != 'return':
            name = self.take('word').value if first == 'local' else first
            self.take('=')
        result = self.value()
        if self.peek().kind == ';':
            self.take(';')
        if name and self.peek().kind == 'word' and self.peek().value == 'return':
            self.take()
            if self.take('word').value != name:
                self.error('Return does not refer to the literal filter table.')
            if self.peek().kind == ';':
                self.take(';')
        self.take('eof')
        rules = result.get('rules') if isinstance(result, dict) else result
        if not isinstance(rules, list) or not rules or any(not isinstance(rule, dict) for rule in rules):
            self.error('Not a compatible literal filter: expected a nonempty rules table.')
        return result, rules
