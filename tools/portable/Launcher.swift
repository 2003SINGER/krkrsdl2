import Foundation

// Portable KiriKiri launcher. Arguments are deliberately strict: an unknown
// flag must fail before any path is created or any process is started.
let usageText = """
usage: Launcher [--diagnostic] [--check-paths] [--help]
  --diagnostic   run hidden and use the independent Save-test/ directory
                 (never reads or writes the player Save/ directory)
  --check-paths  print the exact argv that would be executed, then exit
  --help, -h     show this text
"""

func failArgument(_ message: String) -> Never {
    fputs("\(message)\n\(usageText)\n", stderr)
    exit(2)
}

var diagnostic = false
var checkPaths = false
var showHelp = false
for argument in CommandLine.arguments.dropFirst() {
    if argument.hasPrefix("-psn_") { continue } // LaunchServices process serial number
    switch argument {
    case "--diagnostic": diagnostic = true
    case "--check-paths": checkPaths = true
    case "--help", "-h": showHelp = true
    default: failArgument("unknown argument: \(argument)")
    }
}
if showHelp {
    print(usageText)
    exit(0)
}

// Layout for a data.xp3 game with an explicit, trusted patch.tjs.
let bundle = Bundle.main.bundleURL
let root = bundle.deletingLastPathComponent()
let game = root.appendingPathComponent("Game")
let normalSave = root.appendingPathComponent("Save")
let testSave = root.appendingPathComponent("Save-test")
let targetSave = diagnostic ? testSave : normalSave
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

var args = [engine.path, entry.path, "-datapath=" + targetSave.path + "/", "-debugwin=no",
            "-deffont=Heiti SC", "-portable-init=" + initScript.path,
            "-portable-patch=" + patch.path, "-portable-assets=" + assets.path + "/",
            "-game-root=" + game.path + "/"]
if diagnostic {
    args += ["--diagnostic", "--test-save-dir=" + testSave.path + "/"]
}
if checkPaths {
    print(args)
    exit(0)
}

do {
    try files.createDirectory(at: targetSave, withIntermediateDirectories: true)
} catch {
    fputs("cannot create save directory \(targetSave.path): \(error.localizedDescription)\n", stderr)
    exit(1)
}
guard files.changeCurrentDirectoryPath(game.path) else {
    fputs("cannot enter game directory \(game.path)\n", stderr)
    exit(1)
}
var argv = args.map { strdup($0) } + [nil]
execv(engine.path, &argv)
perror("krkrsdl2")
exit(1)
