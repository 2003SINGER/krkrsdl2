"""Pass two desktop binaries, built with OPTION_ENABLE_PORTABLE_KAG ON and OFF."""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

probe = """
if (typeof global.KAGParser == "undefined") System.exit(42);
if (typeof global.MenuItem == "undefined") System.exit(43);
if (typeof global.TextRenderBase == "undefined") System.exit(56);
if (typeof Storages.dirlist != "Object") System.exit(57);
if (global.patchMarker != 7) System.exit(48);
var values = %["left"=>2, "right"=>3];
var keys = Scripts.getObjectKeys(values);
if (keys.count != 2 || keys.find("left") < 0) System.exit(49);
var csv = new CSVParser(null,44);
csv.init('one,"two,three",four');
var row = csv.getNextLine();
if (row.count != 3 || row[1] != "two,three") System.exit(50);
if (typeof System.addFont != "Object") System.exit(51);
var parser = new KAGParser();
parser.loadScenario("embed.ks");
if (parser.getNextTag().tagname != "testtag") System.exit(52);
parser.clear();
parser.loadScenario("literal.ks");
if (parser.getNextTag().tagname != "ch") System.exit(53);
parser.clear();
var record = %[];
Scripts.foreach(values,function(k,v,out){out[k]=v;},record);
if (!Scripts.equalStruct(record,Scripts.clone(values))) System.exit(54);
if (Scripts.getObjectCount(record)!=2) System.exit(55);
var rows = ["test"];
rows.save2(System.dataPath+"check.cfu");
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
        options = []
        if script == probe:
            portable = Path(__file__).resolve().parents[1] / "tools/portable"
            assets = folder / "Patches/common"
            assets.mkdir(parents=True)
            for name in ("kag.tjs", "TextRenderBase.tjs"):
                shutil.copyfile(portable / name, assets / name)
            (assets / "compat.tjs").write_text("var initMarker = 6;", encoding="ascii")
            patch = folder / "test patch.tjs"
            patch.write_text("var patchMarker = initMarker + 1;", encoding="ascii")
            (folder / "embed.ks").write_text("""[emb escape=false exp="'[testtag]'"]""")
            (folder / "literal.ks").write_text("""[emb exp="'[testtag]'"]""")
            options = [f"-portable-init={portable / 'init.tjs'}", f"-portable-assets={assets}/",
                       f"-portable-patch={patch}"]
        result = subprocess.run([Path(binary).resolve(), folder, *options, "-datapath=" + str(folder) + "/",
                                 "-debugwin=no"], cwd=folder, timeout=20)
        if result.returncode != 41:
            raise SystemExit(f"{binary} returned {result.returncode}, expected 41")
        if script == probe and not (folder / "check.cfu").stat().st_size:
            raise SystemExit("empty config")
        if list(folder.glob("*.console.log")):
            raise SystemExit("unexpected console log in save directory")
        print(f"{binary} passed")


def test_diagnostic(binary):
    """Diagnostic mode must stay hidden and redirect all writes to the test dir."""
    marker = """
var rows = ["test"];
rows.save(System.dataPath + "check.cfu");
System.exit(41);
"""
    with tempfile.TemporaryDirectory(prefix="KAG diag ") as temp:
        folder = Path(temp).resolve()
        (folder / "startup.tjs").write_text(marker, encoding="ascii")
        normal = folder / "normal-save"
        normal.mkdir()
        # Both --test-save-dir=DIR and the separate argument form must redirect
        # saves. The second form pre-creates its directory, ensuring it is not
        # mistaken for the project directory.
        for label, extra in (
            ("equals", ["--diagnostic", f"--test-save-dir={folder / 'test-save'}/"]),
            ("separate", ["--diagnostic", "--test-save-dir", str(folder / "test save 2")]),
        ):
            test_dir = folder / ("test-save" if label == "equals" else "test save 2")
            if label == "separate":
                test_dir.mkdir()
            result = subprocess.run(
                [Path(binary).resolve(), folder, f"-datapath={normal}/", *extra, "-debugwin=no"],
                cwd=folder, timeout=20)
            if result.returncode != 41:
                raise SystemExit(f"diagnostic {label}: {binary} returned {result.returncode}, expected 41")
            if not (test_dir / "check.cfu").exists():
                raise SystemExit(f"diagnostic {label}: marker was not written to the test save directory")
            if (normal / "check.cfu").exists() or list(normal.iterdir()):
                raise SystemExit(f"diagnostic {label}: normal save directory was written")
            print(f"{binary} diagnostic ({label}) passed")
        for label, extra in (
            ("missing-test-dir", ["--diagnostic"]),
            ("test-dir-without-diagnostic", ["--test-save-dir", str(folder / "other")]),
            ("empty-test-dir", ["--diagnostic", "--test-save-dir="]),
        ):
            result = subprocess.run(
                [Path(binary).resolve(), folder, f"-datapath={normal}/", *extra, "-debugwin=no"],
                cwd=folder, timeout=20)
            if result.returncode != 2:
                raise SystemExit(f"diagnostic {label}: {binary} returned {result.returncode}, expected 2")
            print(f"{binary} diagnostic rejection ({label}) passed")


test_diagnostic(on)
