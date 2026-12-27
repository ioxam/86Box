// not-responding.swift: starts the 86Box app several times and counts how often macOS calls it "not responding" (macOS only)
// swiftc -O -o not-responding not-responding.swift; not-responding <86Box.app> <starts> <home folder> [arguments of 86Box...]
// The app gets <home folder> as its home: put the settings and machine list to be tested there (Library/Preferences/86Box,
// Library/Application Support/86Box), so that yours stay as they are. Each start is brought to the front, as a click would do:
// an app that never handles its first events is called unresponsive only then. Uses two functions of macOS that are not
// documented. Takes about 5 seconds a start and the front of the screen: don't type meanwhile.
import AppKit

typealias Connection = @convention(c) () -> Int32
typealias Unresponsive = @convention(c) (Int32, UnsafeMutableRawPointer) -> Bool
typealias ProcessNumber = @convention(c) (pid_t, UnsafeMutableRawPointer) -> Int32

func function<T>(_ library: String, _ name: String) -> T {
    guard let l = dlopen(library, RTLD_NOW), let f = dlsym(l, name) else { print("this macOS has no \(name)"); exit(2) }
    return unsafeBitCast(f, to: T.self)
}
let connection: Connection = function("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", "SLSMainConnectionID")
let unresponsive: Unresponsive = function("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", "SLSEventIsAppUnresponsive")
let processNumber: ProcessNumber = function("/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices", "GetProcessForPID")

let arguments = CommandLine.arguments
guard arguments.count >= 4, let starts = Int(arguments[2]) else { print("not-responding <86Box.app> <starts> <home folder> [arguments]"); exit(2) }
let home = URL(fileURLWithPath: arguments[3]).path
let front = NSWorkspace.shared.frontmostApplication
func wait(_ seconds: Double) { RunLoop.main.run(until: Date(timeIntervalSinceNow: seconds)) }

var bad = 0
for i in 1...starts {
    let how = NSWorkspace.OpenConfiguration()
    how.createsNewApplicationInstance = true
    how.addsToRecentItems = false
    how.environment = ["HOME": home, "CFFIXED_USER_HOME": home]
    how.arguments = Array(arguments.dropFirst(4))
    var app: NSRunningApplication?
    var ready = false
    NSWorkspace.shared.openApplication(at: URL(fileURLWithPath: arguments[1]), configuration: how) { a, e in
        app = a
        if let e = e { print("start \(i): \(e.localizedDescription)") }
        ready = true
    }
    while !ready { wait(0.05) }
    guard let a = app else { exit(2) }
    wait(2)
    a.activate(options: [.activateAllWindows])
    wait(2)
    var number: (UInt32, UInt32) = (0, 0)
    let hangs = a.isTerminated || processNumber(a.processIdentifier, &number) != 0 || unresponsive(connection(), &number)
    bad += hangs ? 1 : 0
    print("start \(i): \(a.isTerminated ? "ended by itself" : hangs ? "NOT RESPONDING" : "responding")")
    kill(a.processIdentifier, SIGKILL)
    wait(0.5)
}
front?.activate(options: [])
print("\(bad) of \(starts) starts bad")
exit(bad > 0 ? 1 : 0)
