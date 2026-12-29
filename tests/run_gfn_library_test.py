"""Run the actual GeForce NOW library code against fixture catalog answers."""
from pathlib import Path
import shutil
import tempfile

from run_gfn_network_test import ROOT, build_and_run, prepare_jansson


def between(text, start, end):
    first = text.index(start)
    return text[first:text.index(end, first)]


def run():
    with tempfile.TemporaryDirectory(prefix="kasumi-library-") as temp:
        work = Path(temp)
        prepare_jansson(work)
        production = (ROOT / "source/gfn_client.c").read_text(encoding="utf-8")
        (work / "gfn_library_under_test.inc").write_text(
            between(production, "static bool library_has(const GfnGame *game);\n",
                    "#define LIBRARY_CACHE_PATH") +
            between(production, "/* Which games the account has in its library",
                    "/* The owned library is kept on the SD card"), encoding="utf-8")
        shutil.copy2(ROOT / "tests/gfn_library_test.c", work / "test.c")
        build_and_run(work)


if __name__ == "__main__":
    run()
