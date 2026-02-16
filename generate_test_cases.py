#!/usr/bin/env python3

import random
from pathlib import Path

class Generator:
    REL_OPS = ['==', '<', '>', '<=', '>=', '<>']
    ADD_OPS = ['+', '-', 'or']
    MULT_OPS = ['*', '/', 'and']
    TYPES = ['integer', 'float']
    VIS = ['public', 'private']

    def __init__(self):
        self.class_names = []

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
        if random.random() < 0.6:
            return str(random.randint(0, 99999))
        v = random.uniform(0.1, 9999)
        if random.random() < 0.3:
            e = random.randint(-5, 5)
            s = f"{v * (10 ** e):.10e}"
        else:
            s = f"{v:.6f}"
        return self._normalize_float(s)

    def arith_expr(self, depth=0, max_depth=2):
        if depth >= max_depth or random.random() < 0.4:
            choice = random.random()
            if choice < 0.4:
                return self.ident()
            elif choice < 0.7:
                return self.number()
            else:
                return f"({self.arith_expr(depth + 1, max_depth)})"

        left = self.arith_expr(depth + 1, max_depth)
        if random.random() < 0.5:
            op = random.choice(self.ADD_OPS)
            right = self.arith_expr(depth + 1, max_depth)
        else:
            op = random.choice(self.MULT_OPS)
            right = self.arith_expr(depth + 1, max_depth)
        return f"{left} {op} {right}"

    def rel_expr(self):
        left = self.arith_expr(max_depth=2)
        op = random.choice(self.REL_OPS)
        right = self.arith_expr(max_depth=2)
        return f"{left} {op} {right}"

    def variable(self):
        var = self.ident()
        if random.random() < 0.2:
            var += f"[{self.arith_expr(max_depth=1)}]"
        return var

    def stmt(self, indent="    "):
        kind = random.choices(
            ['assign', 'if', 'while', 'write', 'return', 'call'],
            weights=[30, 15, 15, 20, 10, 10],
            k=1
        )[0]

        if kind == 'assign':
            return f"{indent}{self.variable()} = {self.arith_expr()};"

        elif kind == 'write':
            return f"{indent}write({self.arith_expr()});"

        elif kind == 'return':
            return f"{indent}return ({self.arith_expr()});"

        elif kind == 'call':
            args = ', '.join(self.arith_expr(max_depth=1) for _ in range(random.randint(0, 3)))
            return f"{indent}{self.ident()}({args});"

        elif kind == 'if':
            then_part = self.stat_block(indent)
            else_part = self.stat_block(indent)
            return f"{indent}if ({self.rel_expr()}) then\n{then_part}{indent}else\n{else_part}{indent};"

        else:
            body = self.stat_block(indent)
            return f"{indent}while ({self.rel_expr()})\n{body}{indent};"

    def stat_block(self, indent="    "):
        if random.random() < 0.7:
            stmts = [self.stmt(indent + "  ") for _ in range(random.randint(1, 3))]
            return f"{indent}do\n" + '\n'.join(stmts) + f"\n{indent}end\n"
        else:
            return self.stmt(indent) + "\n"

    def var_decl(self, indent="    "):
        var_type = random.choice(self.TYPES)
        name = self.ident()
        if random.random() < 0.3:
            size = random.randint(1, 100)
            return f"{indent}{var_type} {name}[{size}];"
        return f"{indent}{var_type} {name};"

    def func_params(self):
        if random.random() < 0.2:
            return ""
        params = []
        for _ in range(random.randint(1, 4)):
            ptype = random.choice(self.TYPES + self.class_names[:1])
            pname = self.ident()
            if random.random() < 0.2:
                pname += "[]"
            params.append(f"{ptype} {pname}")
        return ', '.join(params)

    def func_def(self, class_name=None):
        fname = self.ident()
        params = self.func_params()
        ret_type = random.choice(self.TYPES + ['void'])

        if class_name:
            head = f"{class_name}::{fname}({params}) : {ret_type}"
        else:
            head = f"{fname}({params}) : {ret_type}"

        local_vars = []
        if random.random() < 0.7:
            for _ in range(random.randint(1, 4)):
                local_vars.append(self.var_decl())

        stmts = [self.stmt() for _ in range(random.randint(2, 6))]

        result = [head]
        if local_vars:
            result.append("  local")
            result.extend(local_vars)
        result.append("  do")
        result.extend(stmts)
        result.append("  end")
        return '\n'.join(result) + '\n'

    def class_decl(self):
        cname = self.ident(6).upper()
        self.class_names.append(cname)

        inh = ""
        if random.random() < 0.2 and len(self.class_names) > 1:
            inh = f" inherits {random.choice(self.class_names[:-1])}"

        members = []

        for _ in range(random.randint(2, 5)):
            vis = random.choice(self.VIS)
            mtype = random.choice(self.TYPES + self.class_names[:2])
            mname = self.ident()
            if random.random() < 0.2:
                mname += f"[{random.randint(1, 50)}]"
            members.append(f"  {vis} {mtype} {mname};")

        for _ in range(random.randint(1, 3)):
            vis = random.choice(self.VIS)
            fname = self.ident()
            params = self.func_params()
            ret_type = random.choice(self.TYPES + ['void'])
            members.append(f"  {vis} {fname}({params}) : {ret_type};")

        result = f"class {cname}{inh} {{\n"
        result += '\n'.join(members)
        result += "\n};\n"
        return result

    def main_func(self):
        local_vars = []
        for _ in range(random.randint(2, 5)):
            local_vars.append(self.var_decl())

        stmts = [self.stmt() for _ in range(random.randint(3, 8))]

        result = ["main"]
        if local_vars:
            result.append("  local")
            result.extend(local_vars)
        result.append("  do")
        result.extend(stmts)
        result.append("  end")
        return '\n'.join(result) + '\n'

    def file(self, tokens, path):
        pieces = ["// Auto-generated test file\n", f"// Target tokens: ~{tokens}\n\n"]
        est = 0

        num_classes = max(1, min(tokens // 1200, random.randint(2, 5)))
        for _ in range(num_classes):
            pieces.append("// ====== Class declaration ====== //\n")
            pieces.append(self.class_decl())
            pieces.append("\n")
            est += 300

        pieces.append("// ====== Function Definitions ====== //\n")
        while est < tokens - 600:
            if self.class_names and random.random() < 0.6:
                cname = random.choice(self.class_names)
                pieces.append(self.func_def(class_name=cname))
            else:
                pieces.append(self.func_def())
            pieces.append("\n")
            est += 240

            if random.random() < 0.1:
                pieces.append(f"/* Block comment {random.randint(1,1000)} */\n")
                est += 30

        pieces.append("// ====== main ====== //\n")
        pieces.append(self.main_func())

        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(''.join(pieces))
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
