"""
[흐름]
.msg → [2. 파싱] → Message 객체 → [3. 타입 해시] → [4. 코드 생성] → [5. 파일 쓰기] → .hpp
                      ↑
                [1. 타입 매핑표]
                
입력: .../<pkg>/msg/<Name>.msg
출력: <출력 폴더>/<pkg>/msg/<name_snake>.hpp (C++ 타입: <pkg>::msg::<Name>)
"""

import argparse
import hashlib
import os
import re
import sys

# 1. 타입 매핑

PRIMITIVES = {
    "bool": "bool",
    "byte": "uint8_t",
    "char": "uint8_t",
    "int8": "int8_t",
    "uint8": "uint8_t",
    "int16": "int16_t",
    "uint16": "uint16_t",
    "int32": "int32_t",
    "uint32": "uint32_t",
    "int64": "int64_t",
    "uint64": "uint64_t",
    "float32": "float",
    "float64": "double",
    "string": "std::string",
}

IDENT = re.compile(r"^[A-Za-z][A-Za-z0-9_]*$")


def fail(where, msg):
    sys.exit(f"msggen: {where}: {msg}")


def to_snake(name):
    """TwistStamped → twist_stamped, Vector3 → vector3"""
    s = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", name)
    s = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", s)
    return s.lower()

    

# 2. 파싱: .msg 텍스트 → Message 객체

class Field:
    def __init__(self, base, array, name, default=None):
        self.base = base        # "int32" 또는 "geometry_msgs/Vector3"
        self.array = array      # None(단일) | "seq"(가변 배열) | int(고정 배열 길이)
        self.name = name        
        self.default = default  # 기본값 문자열 또는 None

class Constant:
    def __init__(self, base, name, value):
        self.base, self.name, self.value = base, name, value
        self.fields = []
        self.constants = []

class Message:
    def __init__(self, pkg, name, path):
        self.pkg, self.name, self.path = pkg, name, path
        self.fields = []
        self.constants = []

    @property
    def key(self):          # 레지스트리 키: "geometry_msgs/Vector3"
        return f"{self.pkg}/{self.name}"

    @property
    def type_name(self):    # 타입 이름: "geometry_msgs/msg/Vector3"
        return f"{self.pkg}/msg/{self.name}"


def strip_comment(line):
    """'#" 이후를 지운다. 단, 따옴표 안의 '#"은 남긴다."""
    out, quote = [], None
    for ch in line:
        if quote:
            out.append(ch)
            if ch == quote:
                quote = None
        elif ch in "\"'":
            quote = ch
            out.append(ch)
        elif ch == "#":
            break
        else:
            out.append(ch)
    return "".join(out).strip()


def parse_type(token, pkg, where):
    """'int32[3]' → ('int32', 3),  'Vector3[]' → ('<pkg>/Vector3', 'seq')"""
    array = None
    m = re.match(r"^(.*)\[(<=)?(\d*)\]$", token)
    if m:
        token = m.group(1)
        if m.group(3) and not m.group(2):
            array = int(m.group(3))     # T[N]
        else:
            array = "seq"               # T[] 또는 T[<=N]
    token = re.sub(r"<=\d+$", "", token)  # string<=N → string

    if token in PRIMITIVES:
        return token, array
    if "/" in token:                    # pkg/Type
        other_pkg, name = token.split("/", 1)
        return f"{other_pkg}/{name}", array
    if not IDENT.match(token):
        fail(where, f"invalid type '{token}'")
    return f"{pkg}/{token}", array      # 같은 패키지의 Type


def parse_file(path):
    parts = os.path.normpath(path).split(os.sep)
    if len(parts) < 3 or parts[-2] != "msg" or not path.endswith(".msg"):
        fail(path, "file must be located at <pkg>/msg/<Name>.msg")
    pkg, name = parts[-3], os.path.splitext(parts[-1])[0]
    msg = Message(pkg, name, path)

    with open(path, encoding="utf-8") as f:
        for lineno, raw in enumerate(f, 1):
            where = f"{path}:{lineno}"
            line = strip_comment(raw)
            if not line:
                continue

            type_token, _, rest = line.partition(" ")
            rest = rest.strip()
            base, array = parse_type(type_token, pkg, where)

            # 상수: "int32 MAX=10"
            if "=" in rest and not rest.startswith(("\"", "'")):
                cname, _, cval = rest.partition("=")
                if base not in PRIMITIVES or array is not None:
                    fail(where, "constants must be a primitive, non-array type")
                msg.constants.append(Constant(base, cname.strip(), cval.strip()))
                continue

            # 필드: "int32 x" 또는 "int32 x 5"
            fname, _, default = rest.partition(" ")
            if not IDENT.match(fname):
                fail(where, f"invalid field name '{fname}'")
            msg.fields.append(Field(base, array, fname, default.strip() or None))
    return msg



# 3. 타입 해시: 정의를 정규화한 텍스트의 SHA-256 앞 8바이트

def canonical(msg, registry, stack=()):
    if msg.key in stack:
        fail(msg.path, f"recursive definition: {' -> '.join(stack + (msg.key,))}")
    lines = [msg.type_name]
    for c in msg.constants:
        lines.append(f"const {c.base} {c.name}={c.value}")
    for f in msg.fields:
        arr = "" if f.array is None else ("[]" if f.array == "seq" else f"[{f.array}]")
        if f.base in PRIMITIVES:
            t = f.base
        else:
            t = "{" + canonical(registry[f.base], registry, stack + (msg.key,)) + "}"
        lines.append(f"{t}{arr} {f.name}")
    return "\n".join(lines)


def type_hash(msg, registry):
    digest = hashlib.sha256(canonical(msg, registry).encode("utf-8")).digest()
    return int.from_bytes(digest[:8], "little")


# 4. 코드 생성: Message → C++ 헤더 문자열

def cpp_base(base):
    if base in PRIMITIVES:
        return PRIMITIVES[base]
    pkg, name = base.split("/")
    return f"::{pkg}::msg::{name}"


def cpp_type(field):
    b = cpp_base(field.base)
    if field.array == "seq":
        return f"std::vector<{b}>"
    if isinstance(field.array, int):
        return f"std::array<{b}, {field.array}>"
    return b


def cpp_literal(base, value):
    value = value.strip()
    if base == "string":
        if value[:1] in "\"'":
            value = value[1:-1]
        return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'
    if base == "bool":
        return "true" if value.lower() in ("true", "1") else "false"
    if base == "float32":
        return value + ("f" if any(c in value for c in ".eE") else ".0f")
    return value


def field_initializer(field):
    if field.default is None:
        return "{}"
    if field.array is None:
        return "{" + cpp_literal(field.base, field.default) + "}"
    items = [i for i in field.default.strip().strip("[]").split(",") if i.strip()]
    inner = ", ".join(cpp_literal(field.base, i) for i in items)
    return "{{" + inner + "}}" if isinstance(field.array, int) else "{" + inner + "}"


def generate(msg, registry):
    for f in msg.fields:
        if f.base not in PRIMITIVES and f.base not in registry:
            fail(msg.path, f"unknown message type '{f.base}' (pass its .msg file too)")

    nested_includes = sorted({
        f"{f.base.split('/')[0]}/msg/{to_snake(f.base.split('/')[1])}.hpp"
        for f in msg.fields if f.base not in PRIMITIVES
    })

    out = []
    w = out.append
    w(f"// 자동 생성 파일입니다. 직접 수정하지 마세요. (source: {msg.pkg}/msg/{msg.name}.msg)")
    w("#pragma once")
    w("")
    w("#include <array>")
    w("#include <cstdint>")
    w("#include <string>")
    w("#include <vector>")
    w("")
    w("#include <mini_ros2/interface/cdr.hpp>")
    for inc in nested_includes:
        w(f"#include <{inc}>")
    w("")
    w(f"namespace {msg.pkg} {{")
    w("namespace msg {")
    w("")
    w(f"struct {msg.name} {{")
    w(f'  static constexpr const char* type_name = "{msg.type_name}";')
    w(f"  static constexpr uint64_t type_hash = 0x{type_hash(msg, registry):016x}ULL;")
    for c in msg.constants:
        t = "const char*" if c.base == "string" else PRIMITIVES[c.base]
        w(f"  static constexpr {t} {c.name} = {cpp_literal(c.base, c.value)};")
    w("")
    for f in msg.fields:
        w(f"  {cpp_type(f)} {f.name}{field_initializer(f)};")
    w("")
    w("  void cdr_serialize(::mini_ros2::CdrWriter& w) const {")
    for f in msg.fields:
        w(f"    w.write({f.name});")
    if not msg.fields:
        w("    w.write(uint8_t{0});  // 빈 메시지도 1바이트를 쓴다 (ROS 2 와 동일)")
    w("  }")
    w("")
    w("  void cdr_deserialize(::mini_ros2::CdrReader& r) {")
    for f in msg.fields:
        w(f"    r.read({f.name});")
    if not msg.fields:
        w("    uint8_t unused = 0;")
        w("    r.read(unused);")
    w("  }")
    w("")
    cmp = " && ".join(f"{f.name} == o.{f.name}" for f in msg.fields) or "true"
    w(f"  bool operator==([[maybe_unused]] const {msg.name}& o) const {{ return {cmp}; }}")
    w(f"  bool operator!=(const {msg.name}& o) const {{ return !(*this == o); }}")
    w("};")
    w("")
    w("}  // namespace msg")
    w(f"}}  // namespace {msg.pkg}")
    return "\n".join(out) + "\n"


# 5. main: 모든 파일 파싱 → 레지스트리 → 헤더 쓰기

def write_if_changed(path, text):
    """내용이 같으면 파일을 건드리지 않는다 → 불필요한 재컴파일 방지"""
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            if f.read() == text:
                return False
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    return True


def main():
    ap = argparse.ArgumentParser(description="mini-ros2 .msg code generator")
    ap.add_argument("--out", required=True, help="output include directory")
    ap.add_argument("--stamp", help="file to touch after generation (used by CMake)")
    ap.add_argument("files", nargs="+", help=".msg files")
    args = ap.parse_args()

    messages = [parse_file(p) for p in args.files]
    registry = {m.key: m for m in messages}
    if len(registry) != len(messages):
        sys.exit("msggen: the same message was given twice")

    for m in messages:
        dst = os.path.join(args.out, m.pkg, "msg", to_snake(m.name) + ".hpp")
        changed = write_if_changed(dst, generate(m, registry))
        print(f"msggen: {'wrote' if changed else 'kept '} {dst}")

    if args.stamp:
        with open(args.stamp, "w", encoding="utf-8") as f:
            f.write("\n".join(sorted(registry)) + "\n")


if __name__ == "__main__":
    main()
