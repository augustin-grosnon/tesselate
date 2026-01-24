#!/usr/bin/env python3

import random
from pathlib import Path

class Generator:
    OPS = ['==', '<', '>', '<=', '>=']
    TYPES = ['integer', 'float', 'void']
    VIS = ['public', 'private']
    STMT_KINDS = ['assign', 'if', 'while', 'call', 'return']

    def ident(self, n=8):
        alpha = 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ'
        return random.choice(alpha) + ''.join(random.choices(alpha + '0123456789_', k=n - 1))

    def _normalize_float(self, s):
        mant, *exp = s.split('e')
        i, f = mant.split('.')
        f = f.rstrip('0') or '0'
        mant = f"{i}.{f}"
        return f"{mant}e{int(exp[0]):+d}" if exp else mant

    def number(self):
        if random.random() < 0.5:
            return str(random.randint(1, 999999))
        v = random.uniform(1, 9999)
        if random.random() < 0.3:
            e = random.randint(-10, 10)
            s = f"{v * (10 ** e):.15e}"
        else:
            s = f"{v:.15f}"
        return self._normalize_float(s)

    def expr(self, depth=0, max_depth=3):
        if depth >= max_depth:
            return random.choice([self.ident(), self.number()])
        left = self.expr(depth + 1, max_depth)
        right = self.expr(depth + 1, max_depth)
        return f"{left} {random.choice(self.OPS)} {right}"

    def stmt(self):
        kind = random.choice(self.STMT_KINDS)
        if kind == 'assign':
            return f"{self.ident()} = {self.expr(max_depth=2)};"
        if kind == 'call':
            args = ', '.join(self.expr(max_depth=1) for _ in range(random.randint(0, 4)))
            return f"{self.ident()}({args});"
        if kind == 'return':
            return f"return {self.expr(max_depth=2)};"
        if kind == 'if':
            then_stmt = self.stmt()
            else_stmt = self.stmt()
            return f"if ({self.expr(max_depth=2)}) then\n    {then_stmt}\nelse\n    {else_stmt}\nend"
        body = '\n    '.join(self.stmt() for _ in range(random.randint(1, 3)))
        return f"while ({self.expr(max_depth=2)}) do\n    {body}\nend"

    def func(self):
        params = ', '.join(f"{random.choice(self.TYPES[:2])} {self.ident()}" for _ in range(random.randint(0, 4)))
        body = '\n    '.join(self.stmt() for _ in range(random.randint(3, 8)))
        return f"{random.choice(self.TYPES)} {self.ident()}({params}) {{\n    {body}\n}}\n"

    def cls(self):
        inh = f" inherits {self.ident(6)}" if random.random() < 0.3 else ''
        members = [
            f"    {random.choice(self.VIS)} {random.choice(self.TYPES[:2] + [self.ident()])} {self.ident()};"
            for _ in range(random.randint(2, 5))
        ]
        for _ in range(random.randint(1, 3)):
            params = ', '.join(f"{random.choice(self.TYPES[:2])} {self.ident()}" for _ in range(random.randint(0, 3)))
            body = '\n        '.join(self.stmt() for _ in range(random.randint(2, 5)))
            members.append(
                f"    {random.choice(self.VIS)} {random.choice(self.TYPES)} {self.ident()}({params}) {{\n"
                f"        {body}\n"
                f"    }}"
            )
        return f"class {self.ident(6)}{inh} {{\n" + '\n'.join(members) + "\n};\n"

    def file(self, tokens, path):
        pieces = ["// Auto-generated test file\n", f"// Target tokens: ~{tokens}\n\n"]
        est = 0
        choices = [(self.cls, 50), (self.func, 30), (self.stmt, 10)]
        while est < tokens:
            kind = random.choices([c for c, _ in choices], weights=[50, 30, 10], k=1)[0]
            code = kind() if kind is not self.stmt else kind() + "\n"
            est += {self.cls: 50, self.func: 30, self.stmt: 10}[kind]
            pieces.append(code)
            if random.random() < 0.1:
                pieces.append(f"// Comment {random.randint(1,1000)}\n")
                est += 3
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text('\n'.join(pieces))
        print(f"Generated {path.name} (~{tokens} tokens)")

def main():
    g = Generator()
    base = Path("Test/Src/Performance")
    for t, n in [
        (1_000, "test_1k"), (5_000, "test_5k"), (10_000, "test_10k"),
        (50_000, "test_50k"), (100_000, "test_100k"),
        (250_000, "test_250k"), (500_000, "test_500k"),
        (1_000_000, "test_1M"),
    ]:
        g.file(t, base / f"{n}.src")

if __name__ == "__main__":
    main()
