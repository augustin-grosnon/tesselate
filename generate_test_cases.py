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
        self.functions = []
        self.declared_methods = []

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

    def int_number(self):
        return str(random.randint(0, 99999))

    def float_number(self):
        v = random.uniform(0.1, 9999)
        if random.random() < 0.3:
            e = random.randint(-5, 5)
            s = f"{v * (10 ** e):.10e}"
        else:
            s = f"{v:.6f}"
        return self._normalize_float(s)

    def arith_expr(self, depth=0, max_depth=2, expected_type=None, scope_vars=None):
        if depth >= max_depth or random.random() < 0.4:
            choice = random.random()
            if expected_type == 'integer':
                return self.int_number()
            if expected_type == 'float':
                return self.float_number()

            if choice < 0.4:
                if scope_vars:
                    candidates = []
                    for (t, n, ia) in scope_vars:
                        if expected_type is None or t == expected_type:
                            if ia:
                                candidates.append(f"{n}[{self.int_number()}]")
                            else:
                                candidates.append(n)
                    if candidates:
                        return random.choice(candidates)
                return self.number()
            if choice < 0.7:
                return self.number()
            return f"({self.arith_expr(depth + 1, max_depth, expected_type=expected_type, scope_vars=scope_vars)})"

        left = self.arith_expr(depth + 1, max_depth, expected_type=expected_type, scope_vars=scope_vars)
        if random.random() < 0.5:
            op = random.choice(self.ADD_OPS)
            right = self.arith_expr(depth + 1, max_depth, expected_type=expected_type, scope_vars=scope_vars)
        else:
            op = random.choice(self.MULT_OPS)
            right = self.arith_expr(depth + 1, max_depth, expected_type=expected_type, scope_vars=scope_vars)
        return f"{left} {op} {right}"

    def rel_expr(self, scope_vars=None):
        left = self.arith_expr(max_depth=2, expected_type=None, scope_vars=scope_vars)
        op = random.choice(self.REL_OPS)
        right = self.arith_expr(max_depth=2, expected_type=None, scope_vars=scope_vars)
        return f"{left} {op} {right}"

    def variable(self, scope_vars=None):
        if scope_vars:
            t,n,ia = random.choice(scope_vars)
            if ia:
                return f"{n}[{self.int_number()}]"
            return n
        else:
            return self.number()

    def stmt(self, indent="    ", scope_vars=None, functions=None, current_ret_type=None):
        kinds = ['assign', 'if', 'while', 'write', 'call']
        weights = [30, 15, 15, 25, 15]
        if current_ret_type and current_ret_type != 'void':
            kinds.append('return')
            weights.append(10)
        kind = random.choices(kinds, weights=weights, k=1)[0]

        if kind == 'assign':
            if scope_vars:
                vtype, vname, is_array = random.choice(scope_vars)
                left = vname
                if is_array:
                    idx = self.int_number()
                    left = f"{vname}[{idx}]"
                expr = self.arith_expr(expected_type=vtype if vtype in ('integer', 'float') else None, scope_vars=scope_vars)
                return f"{indent}{left} = {expr};"
            else:
                return f"{indent}write({self.arith_expr(scope_vars=scope_vars)});"

        elif kind == 'write':
            return f"{indent}write({self.arith_expr(scope_vars=scope_vars)});"

        elif kind == 'return':
            if current_ret_type in ('integer', 'float'):
                expr = self.arith_expr(expected_type=current_ret_type, scope_vars=scope_vars)
                return f"{indent}return ({expr});"
            else:
                if scope_vars:
                    candidates = [(t, n, ia) for (t, n, ia) in scope_vars if t == current_ret_type]
                    if candidates:
                        t, n, ia = random.choice(candidates)
                        if ia:
                            return f"{indent}return ({n}[{self.int_number()}]);"
                        return f"{indent}return ({n});"
                return f"{indent}return ({self.ident()});"

        elif kind == 'call':
            if functions:
                func = random.choice(functions)
                fname, fret, fparams, is_method, fclass = func
                ok = True
                args = []
                for (ptype, pname, pia) in (fparams or []):
                    found = None
                    if scope_vars:
                        for (vt, vn, via) in scope_vars:
                            if vt == ptype:
                                if via:
                                    found = f"{vn}[{self.int_number()}]"
                                else:
                                    found = vn
                                break
                    if found is None:
                        ok = False
                        break
                    args.append(found)
                if ok:
                    return f"{indent}{fname}({', '.join(args)});"
            return f"{indent}write({self.arith_expr(scope_vars=scope_vars)});"

        elif kind == 'if':
            then_part = self.stat_block(indent, scope_vars=scope_vars, functions=functions, current_ret_type=current_ret_type)
            else_part = self.stat_block(indent, scope_vars=scope_vars, functions=functions, current_ret_type=current_ret_type)
            return f"{indent}if ({self.rel_expr(scope_vars=scope_vars)}) then\n{then_part}{indent}else\n{else_part}{indent};"

        else:
            body = self.stat_block(indent, scope_vars=scope_vars, functions=functions, current_ret_type=current_ret_type)
            return f"{indent}while ({self.rel_expr(scope_vars=scope_vars)})\n{body}{indent};"

    def stat_block(self, indent="    ", scope_vars=None, functions=None, current_ret_type=None):
        if random.random() < 0.7:
            stmts = []
            for _ in range(random.randint(1, 3)):
                s = self.stmt(indent + "  ", scope_vars=scope_vars, functions=functions, current_ret_type=current_ret_type)
                stmts.append(s)
                if s.strip().startswith('return') or ' return (' in s:
                    break
            return f"{indent}do\n" + '\n'.join(stmts) + f"\n{indent}end\n"
        else:
            s = self.stmt(indent, scope_vars=scope_vars, functions=functions, current_ret_type=current_ret_type)
            return s + "\n"

    def var_decl(self, indent="    "):
        var_type = random.choice(self.TYPES)
        name = self.ident()
        if random.random() < 0.3:
            size = random.randint(1, 100)
            return f"{indent}{var_type} {name}[{size}];"
        return f"{indent}{var_type} {name};"

    def func_params(self):
        if random.random() < 0.2:
            return "", []
        params = []
        params_pairs = []
        for _ in range(random.randint(1, 4)):
            ptype = random.choice(self.TYPES + self.class_names[:1])
            pname = self.ident()
            is_array = False
            if random.random() < 0.2:
                is_array = True
            display = f"{ptype} {pname}[]" if is_array else f"{ptype} {pname}"
            params.append(display)
            params_pairs.append((ptype, pname, is_array))
        return ', '.join(params), params_pairs

    def func_def(self, class_name=None, fname=None, params_pairs=None, params_str=None, ret_type=None):
        if fname is None:
            fname = self.ident()
        if params_str is None or params_pairs is None:
            params_str, params_pairs = self.func_params()
        if ret_type is None:
            ret_type = random.choice(self.TYPES + ['void'] + self.class_names[:2])

        if not any(f == fname and r == ret_type for (f, r, _, _, _) in self.functions):
            self.functions.append((fname, ret_type, params_pairs, bool(class_name), class_name))

        if class_name:
            head = f"{class_name}::{fname}({params_str}) : {ret_type}"
        else:
            head = f"{fname}({params_str}) : {ret_type}"

        local_vars = []
        local_pairs = []
        if random.random() < 0.7:
            for _ in range(random.randint(1, 4)):
                decl = self.var_decl()
                local_vars.append(decl)
                parts = decl.strip().split()
                if len(parts) >= 2:
                    vtype = parts[0]
                    vname_raw = parts[1].rstrip(';')
                    if '[' in vname_raw:
                        vname = vname_raw.split('[')[0]
                        is_array = True
                    else:
                        vname = vname_raw
                        is_array = False
                    local_pairs.append((vtype, vname, is_array))

        if ret_type and ret_type != 'void' and ret_type not in ('integer', 'float'):
            if not any(t == ret_type for (t, _, _) in params_pairs + local_pairs):
                name = self.ident()
                decl = f"  {ret_type} {name};"
                local_vars.append(decl)
                local_pairs.append((ret_type, name, False))

        scope_vars = []
        scope_vars.extend(params_pairs)
        scope_vars.extend(local_pairs)

        stmts = []
        need_return = ret_type != 'void'
        has_return = False
        for _ in range(random.randint(2, 6)):
            s = self.stmt(scope_vars=scope_vars, functions=self.functions, current_ret_type=ret_type)
            stmts.append(s)
            if 'return (' in s or s.strip().startswith('return'):
                has_return = True
                break

        if need_return and not has_return:
            if ret_type in ('integer', 'float'):
                expr = self.arith_expr(expected_type=ret_type, scope_vars=scope_vars)
                stmts.append(f"  return ({expr});")
            else:
                candidates = [(t, n, ia) for (t, n, ia) in scope_vars if t == ret_type]
                if candidates:
                    t, n, ia = random.choice(candidates)
                    if ia:
                        stmts.append(f"  return ({n}[{self.int_number()}]);")
                    else:
                        stmts.append(f"  return ({n});")
                else:
                    name = self.ident()
                    stmts.append(f"  return ({name});")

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
            is_array = False
            if random.random() < 0.2:
                is_array = True
                size = random.randint(1, 50)
                members.append(f"  {vis} {mtype} {mname}[{size}];")
            else:
                members.append(f"  {vis} {mtype} {mname};")

        for _ in range(random.randint(1, 3)):
            vis = random.choice(self.VIS)
            fname = self.ident()
            params_str, params_pairs = self.func_params()
            ret_type = random.choice(self.TYPES + ['void'] + self.class_names[:1])
            members.append(f"  {vis} {fname}({params_str}) : {ret_type};")
            self.declared_methods.append((fname, ret_type, params_pairs, cname))

        result = f"class {cname}{inh} {{\n"
        result += '\n'.join(members)
        result += "\n};\n\n"
        return result

    def main_func(self):
        local_vars = []
        local_pairs = []
        for _ in range(random.randint(2, 5)):
            decl = self.var_decl()
            local_vars.append(decl)
            parts = decl.strip().split()
            if len(parts) >= 2:
                vtype = parts[0]
                vname_raw = parts[1].rstrip(';')
                if '[' in vname_raw:
                    vname = vname_raw.split('[')[0]
                    is_array = True
                else:
                    vname = vname_raw
                    is_array = False
                local_pairs.append((vtype, vname, is_array))

        scope_vars = list(local_pairs)

        stmts = []
        for _ in range(random.randint(3, 8)):
            s = self.stmt(scope_vars=scope_vars, functions=self.functions, current_ret_type=None)
            stmts.append(s)
            if s.strip().startswith('return') or ' return (' in s:
                break

        result = ["main"]
        if local_vars:
            result.append("  local")
            result.extend(local_vars)
        result.append("  do")
        result.extend(stmts)
        result.append("  end")
        return '\n'.join(result) + '\n'

    def file(self, tokens, path):
        self.class_names = []
        self.functions = []
        self.declared_methods = []

        pieces = []
        est = 0

        num_classes = max(1, min(tokens // 1200, random.randint(2, 5)))
        for _ in range(num_classes):
            pieces.append(self.class_decl())
            est += 150

        for (fname, ret_type, params_pairs, cname) in self.declared_methods:
            params_str = ', '.join(f"{t} {n}[]" if ia else f"{t} {n}" for (t, n, ia) in params_pairs)
            pieces.append(self.func_def(class_name=cname, fname=fname, params_pairs=params_pairs, params_str=params_str, ret_type=ret_type))
            est += 120

        while est < tokens - 600:
            if self.class_names and random.random() < 0.6:
                cname = random.choice(self.class_names)
                pieces.append(self.func_def(class_name=cname))
                pieces.append('\n')
            else:
                pieces.append(self.func_def())
                pieces.append('\n')
            est += 120

        pieces.append("\n")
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
