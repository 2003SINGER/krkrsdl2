"""Pass two desktop binaries, built with OPTION_ENABLE_PORTABLE_KAG ON and OFF."""
import subprocess
import sys
import tempfile
from pathlib import Path

probe = """
if (typeof global.KAGParser == "undefined") System.exit(42);
if (typeof global.MenuItem == "undefined") System.exit(43);
var parser = new KAGParser();
parser.clear();
var root = new MenuItem(null, "parent");
var child = new MenuItem(null, "child");
root.add(child);
if (root.children.count != 1 || child.parent !== root) System.exit(44);
root.remove(child);
System.exit(root.children.count == 0 ? 41 : 45);
"""
control = """
if (typeof global.KAGParser != "undefined") System.exit(46);
if (typeof global.MenuItem != "undefined") System.exit(47);
System.exit(41);
"""
on, off = sys.argv[1:]
for binary, script in [(on, probe), (off, control)]:
    with tempfile.TemporaryDirectory(prefix="KAG probe ") as temp:
        folder = Path(temp).resolve()
        (folder / "startup.tjs").write_text(script, encoding="ascii")
        result = subprocess.run([Path(binary).resolve(), folder, "-datapath=" + str(folder) + "/",
                                 "-debugwin=no"], cwd=folder, timeout=20)
        if result.returncode != 41:
            raise SystemExit(f"{binary} returned {result.returncode}, expected 41")
        print(f"{binary} passed")
