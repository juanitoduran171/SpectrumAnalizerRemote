#!/usr/bin/env python3
"""Arregla libSystem.B.tbd de la iPhoneOS9.3.sdk de theos/sdks (una sola vez).

A esa SDK le falta liblaunch y varias funciones estándar (memcpy, strcmp...)
que todo iOS trae en libSystem; sin esto el enlazador falla.
Uso: fix-sdk.py $THEOS/sdks/iPhoneOS9.3.sdk
"""
import pathlib, re, sys

lib = pathlib.Path(sys.argv[1]) / "usr/lib"
main = lib / "libSystem.B.tbd"
if main.is_symlink():
    main = main.resolve()
text = main.read_text()

known = set(re.findall(r"[\w$]+", text))
for f in (lib / "system").glob("*.tbd"):
    known |= set(re.findall(r"[\w$]+", f.read_text()))

def drop(match):
    path = match.group(1)
    exists = (lib / "system" / (pathlib.Path(path).stem + ".tbd")).exists()
    return match.group(0) if exists else ""
text = re.sub(r"(/usr/lib/system/[\w.]+\.dylib),?\s*", drop, text)

wanted = """memcpy memmove memset memcmp memchr memccpy bzero bcmp bcopy strcmp strncmp strcpy strncpy
    strlcpy strlcat strchr strlen strnlen strstr""".split()
missing = [f"_{n}" for n in wanted if f"_{n}" not in known]
if missing:
    text = text.replace("_mach_init_routine ]", "_mach_init_routine, " + ", ".join(missing) + " ]")
main.write_text(text)
print("añadidas:", " ".join(missing) or "ninguna")
