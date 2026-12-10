"""Compile a README example against an installed kJSON include and library directory."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("include", type=Path)
parser.add_argument("lib", type=Path)
parser.add_argument("--stream", action="store_true")
args = parser.parse_args()
readme = (Path(__file__).resolve().parents[2] / "README.md").read_text()
blocks = re.findall(r"^```[cC]\n(.*?)^```$", readme, re.M | re.S)
header = "kjson_stream.h" if args.stream else "kjson.h"
source, = (b for b in blocks if f'#include "{header}"' in b and "int main(" in b)
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "example"
    subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-Wall", "-Werror",
                    "-I", args.include, "-x", "c", "-", "-L", args.lib,
                    f"-Wl,-rpath,{args.lib.resolve()}", "-lkjson", "-o", binary],
                   input=source.encode(), check=True)
    result = subprocess.run([binary], input=b'{"items":[1,true]}',
                            capture_output=True, check=True)
    if result.stdout != b"1\ntrue\n":
        raise SystemExit(f"unexpected example output: {result.stdout!r}")
