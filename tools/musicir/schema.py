"""
music-ir.schema.json으로 IR을 검사합니다.

스키마가 사용하는 draft 2020-12의 키워드 가운데 일부만 확인합니다.
확인하는 키워드는 type, const, enum, properties, required, additionalProperties, items, minItems, maxItems, minimum, maximum,
exclusiveMinimum, minLength, pattern, oneOf, $ref입니다.
"""
import json
import os
import re

SCHEMA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "music-ir.schema.json")
TYPES = {"object": dict, "array": list, "string": str, "boolean": bool, "null": type(None)}


def _is(v, t):
    if t == "integer":
        return isinstance(v, int) and not isinstance(v, bool) or isinstance(v, float) and v.is_integer()
    if t == "number":
        return isinstance(v, (int, float)) and not isinstance(v, bool)
    return isinstance(v, TYPES[t])


def errors(doc, schema=None):
    root = schema or json.load(open(SCHEMA))
    out = []

    def walk(v, s, path):
        if "$ref" in s:
            s = root["$defs"][s["$ref"].split("/")[-1]]
        if "type" in s:
            ts = s["type"] if isinstance(s["type"], list) else [s["type"]]
            if not any(_is(v, t) for t in ts):
                out.append(f"{path}: {type(v).__name__}이지만 {'/'.join(ts)}이어야 합니다")
                return
        if "const" in s and v != s["const"]:
            out.append(f"{path}: {v!r}이지만 {s['const']!r}이어야 합니다")
        if "enum" in s and v not in s["enum"]:
            out.append(f"{path}: {v!r}은 {s['enum']} 가운데 하나여야 합니다")
        if "oneOf" in s:
            hits = []
            for sub in s["oneOf"]:
                before = len(out)
                walk(v, sub, path)
                hits.append(len(out) == before)
                del out[before:]
            if sum(hits) != 1:
                out.append(f"{path}: oneOf 가운데 정확히 하나와 일치해야 합니다")
        if isinstance(v, (int, float)) and not isinstance(v, bool):
            if "minimum" in s and v < s["minimum"]:
                out.append(f"{path}: {v} < {s['minimum']}")
            if "maximum" in s and v > s["maximum"]:
                out.append(f"{path}: {v} > {s['maximum']}")
            if "exclusiveMinimum" in s and v <= s["exclusiveMinimum"]:
                out.append(f"{path}: {v} <= {s['exclusiveMinimum']}")
        if isinstance(v, str):
            if len(v) < s.get("minLength", 0):
                out.append(f"{path}: 빈 문자열")
            if "pattern" in s and not re.search(s["pattern"], v):
                out.append(f"{path}: {v!r}이 {s['pattern']}와 일치하지 않습니다")
        if isinstance(v, dict):
            for k in s.get("required", []):
                if k not in v:
                    out.append(f"{path}: {k}가 없습니다")
            props = s.get("properties", {})
            extra = s.get("additionalProperties", True)
            for k, x in v.items():
                if k in props:
                    walk(x, props[k], f"{path}.{k}")
                elif extra is False:
                    out.append(f"{path}: 알 수 없는 키 {k}")
                elif isinstance(extra, dict):
                    walk(x, extra, f"{path}.{k}")
        if isinstance(v, list):
            if len(v) < s.get("minItems", 0):
                out.append(f"{path}: 항목이 {s['minItems']}개보다 적습니다")
            if "maxItems" in s and len(v) > s["maxItems"]:
                out.append(f"{path}: 항목이 {s['maxItems']}개보다 많습니다")
            if "items" in s:
                for i, x in enumerate(v):
                    walk(x, s["items"], f"{path}[{i}]")

    walk(doc, root, "$")
    return out
