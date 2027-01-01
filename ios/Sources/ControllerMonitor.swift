import GameController

/// Tracks whether a physical game controller is connected. The engine (via SDL) reads the controller
/// itself; this only drives the UI (touch pad hidden, companion enlarged).
enum ControllerMonitor {
    static let didChange = Notification.Name("ControllerMonitorDidChange")

    /// Layout testing: `forceController` = YES pretends a controller is connected, NO pretends none is.
    /// (Set with `-forceController YES` at launch, or `defaults write <bundle id> forceController -bool YES`.)
    static var connected: Bool {
        if let f = UserDefaults.standard.object(forKey: "forceController") as? Bool { return f }
        return GCController.controllers().contains { $0.extendedGamepad != nil }
    }

    // Held state per ios_PushPad command (0 Up 1 Down 2 Left 3 Right 4 Select 5 Start 6 A 7 B 8 X 9 Y 10 L 11 R)
    private static var held = [Bool](repeating: false, count: 12)

    private static func set(_ cmd: Int, _ down: Bool) {
        if held[cmd] == down { return }
        held[cmd] = down
        ios_PushPad(Int32(cmd), down ? 1 : 0)
    }

    /// Read the controller with GameController directly (SDL's MFI driver doesn't deliver events when SDL
    /// runs on the engine thread) and feed the engine through the same path the touch pad uses.
    private static func attach(_ c: GCController) {
        guard let g = c.extendedGamepad else { return }
        g.valueChangedHandler = { g, _ in
            let sx = Double(g.leftThumbstick.xAxis.value), sy = Double(g.leftThumbstick.yAxis.value)
            set(0, g.dpad.up.isPressed || sy > 0.5)
            set(1, g.dpad.down.isPressed || sy < -0.5)
            set(2, g.dpad.left.isPressed || sx < -0.5)
            set(3, g.dpad.right.isPressed || sx > 0.5)
            set(4, (g.buttonOptions?.isPressed ?? false))
            set(5, g.buttonMenu.isPressed)
            // Xbox-style positions: east = SNES A, south = SNES B, north = X, west = Y
            set(6, g.buttonB.isPressed)
            set(7, g.buttonA.isPressed)
            set(8, g.buttonY.isPressed)
            set(9, g.buttonX.isPressed)
            set(10, g.leftShoulder.isPressed || g.leftTrigger.value > 0.5)
            set(11, g.rightShoulder.isPressed || g.rightTrigger.value > 0.5)
        }
    }

    static func start() {
        let nc = NotificationCenter.default
        for n in [Notification.Name.GCControllerDidConnect, .GCControllerDidDisconnect] {
            nc.addObserver(forName: n, object: nil, queue: .main) { note in
                if n == .GCControllerDidConnect, let c = note.object as? GCController { attach(c) }
                nc.post(name: didChange, object: nil)
            }
        }
        GCController.controllers().forEach(attach)
        GCController.startWirelessControllerDiscovery {}
    }
}
