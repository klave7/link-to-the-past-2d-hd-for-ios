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

    static func start() {
        let nc = NotificationCenter.default
        for n in [Notification.Name.GCControllerDidConnect, .GCControllerDidDisconnect] {
            nc.addObserver(forName: n, object: nil, queue: .main) { _ in nc.post(name: didChange, object: nil) }
        }
        GCController.startWirelessControllerDiscovery {}
    }
}
