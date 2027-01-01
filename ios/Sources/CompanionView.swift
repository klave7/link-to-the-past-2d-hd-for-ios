import UIKit

/// Bottom screen: the original-style companion (`MinimapView`) plus the touch gamepad.
/// With a physical controller connected (and the pad on AUTO) the pad is hidden and the
/// companion fills the whole bottom half.
final class CompanionView: UIView {
    private let panel = MinimapView()
    private let controls = ControlsView()
    private var controllerConnected = false

    private var showPad: Bool {
        switch MinimapView.padMode {
        case 1: return true
        case 2: return false
        default: return !controllerConnected
        }
    }

    override init(frame: CGRect) {
        super.init(frame: frame)
        backgroundColor = .black
        addSubview(panel); addSubview(controls)
        panel.onSettingsChanged = { [weak self] in self?.relayout() }
        NotificationCenter.default.addObserver(self, selector: #selector(controllerChanged), name: ControllerMonitor.didChange, object: nil)
        controllerChanged()
        Timer.scheduledTimer(withTimeInterval: 1, repeats: true) { [weak self] _ in self?.controllerChanged() }
    }
    required init?(coder: NSCoder) { fatalError() }

    @objc private func controllerChanged() {
        let c = ControllerMonitor.connected
        if c != controllerConnected { controllerConnected = c; relayout() }
    }

    private func relayout() {
        controls.isHidden = false
        UIView.animate(withDuration: 0.25, animations: { self.layoutSubviews() }, completion: { _ in self.controls.isHidden = !self.showPad })
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        let w = bounds.width, h = bounds.height
        controls.frame = bounds
        controls.alpha = showPad ? 1 : 0
        if showPad {
            // keep the original companion's aspect ratio and tuck it between the pad's clusters
            let ph = ControlsView.clusterTop(w, h) - 6
            let pw = min(w - 2 * 0.15 * w - 28, ph * 1240 / 1080)
            let hh = pw * 1080 / 1240
            panel.frame = CGRect(x: (w - pw) / 2, y: 0, width: pw, height: hh)
        } else {
            panel.frame = bounds
        }
        panel.setNeedsDisplay()
    }
}
