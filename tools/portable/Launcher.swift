import Foundation

// Layout for a data.xp3 game with an explicit, trusted patch.tjs.
let bundle = Bundle.main.bundleURL
let root = bundle.deletingLastPathComponent()
let game = root.appendingPathComponent("Game")
let save = root.appendingPathComponent("Save")
let assets = root.appendingPathComponent("Patches/common")
let engine = bundle.appendingPathComponent("Contents/MacOS/krkrsdl2")
let initScript = bundle.appendingPathComponent("Contents/Resources/init.tjs")
let entry = game.appendingPathComponent("data.xp3")
let patch = game.appendingPathComponent("patch.tjs")
let files = FileManager.default
for url in [entry, patch, engine, initScript, assets] where !files.isReadableFile(atPath: url.path) {
    fputs("Missing required path \(url.path)\n", stderr)
    exit(1)
}
try files.createDirectory(at: save, withIntermediateDirectories: true)
guard files.changeCurrentDirectoryPath(game.path) else { exit(1) }
let args = [engine.path, entry.path, "-datapath=" + save.path + "/", "-debugwin=no",
            "-deffont=Heiti SC", "-portable-init=" + initScript.path,
            "-portable-patch=" + patch.path, "-portable-assets=" + assets.path + "/",
            "-game-root=" + game.path + "/"]
var argv = args.map { strdup($0) } + [nil]
execv(engine.path, &argv)
perror("krkrsdl2")
exit(1)
