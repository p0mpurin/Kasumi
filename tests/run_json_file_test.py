"""Run json_file_test.c with cc (Linux, macOS, WSL or MSYS)."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

with tempfile.TemporaryDirectory(prefix="kasumi-json-") as temp:
    work = Path(temp)
    for source in (ROOT / "vendor/jansson/src").iterdir():
        if source.suffix in (".h", ".c"):
            shutil.copy2(source, work / source.name)
    # The vendored configuration is for the Vita.
    (work / "jansson_config.h").write_text(
        "#define JSON_INLINE inline\n#define JSON_INTEGER_IS_LONG_LONG 1\n"
        "#define JSON_HAVE_LOCALECONV 0\n#define JSON_HAVE_ATOMIC_BUILTINS 0\n"
        "#define JSON_HAVE_SYNC_BUILTINS 0\n#define JSON_PARSER_MAX_DEPTH 2048\n")
    (work / "jansson_private_config.h").write_text(
        "#define HAVE_STDINT_H 1\n#define HAVE_SYS_TYPES_H 1\n"
        "#define HAVE_STRTOLL 1\n#define INITIAL_HASHTABLE_ORDER 3\n")
    sources = [str(p) for p in work.glob("*.c")] + [str(ROOT / "source/json_file.c"),
                                                   str(ROOT / "tests/json_file_test.c")]
    subprocess.run([os.environ.get("CC", "cc"), "-w", "-std=gnu11", "-DHAVE_CONFIG_H", f"-I{work}",
                    f"-I{ROOT / 'include'}", *sources, "-lm", "-o", str(work / "test")], check=True)
    subprocess.run([str(work / "test")], cwd=work, check=True)
