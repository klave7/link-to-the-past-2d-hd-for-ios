import UIKit

/// On-screen gamepad. Multi-touch: every finger is mapped to a control; presses are sent to the engine
/// as the same keys the default KeyMap uses (see ios_PushPad).
final class ControlsView: UIView {
    // command ids match ios_PushPad: 0 Up 1 Down 2 Left 3 Right 4 Select 5 Start 6 A 7 B 8 X 9 Y 10 L 11 R
    private var held = Set<Int>()
    private var touchCmds = [UITouch: Set<Int>]()
    private let haptic = UIImpactFeedbackGenerator(style: .light)

    private struct Round { var cmd: Int; var label: String; var center: CGPoint; var r: CGFloat; var color: UIColor }
    private var rounds: [Round] = []
    private var pills: [(cmd: Int, label: String, rect: CGRect)] = []
    private var dpadCenter = CGPoint.zero
    private var dpadR: CGFloat = 0

    override init(frame: CGRect) {
        super.init(frame: frame)
        isMultipleTouchEnabled = true
        backgroundColor = .clear
    }
    required init?(coder: NSCoder) { fatalError() }

    /// Y of the top of the tallest control cluster for a given size; the companion panel sits above it.
    static func clusterTop(_ w: CGFloat, _ h: CGFloat) -> CGFloat {
        let m: CGFloat = 14
        return min(h - m - 2 * 0.10 * w, h - m - 2 * (0.07 + 0.042) * w)
    }

    override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? {
        // the pad covers the whole bottom half; only its controls take touches, the rest falls through to the companion
        commands(at: point).isEmpty ? nil : self
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        let w = bounds.width, h = bounds.height, m: CGFloat = 14
        dpadR = 0.10 * w
        dpadCenter = CGPoint(x: m + dpadR, y: h - m - dpadR)
        let d = 0.07 * w, br = 0.042 * w
        let bc = CGPoint(x: w - m - d - br, y: h - m - d - br)
        rounds = [
            Round(cmd: 9, label: "Y", center: CGPoint(x: bc.x - d, y: bc.y), r: br, color: UIColor(red: 0.95, green: 0.8, blue: 0.2, alpha: 1)),
            Round(cmd: 7, label: "B", center: CGPoint(x: bc.x, y: bc.y + d), r: br, color: UIColor(red: 0.9, green: 0.3, blue: 0.3, alpha: 1)),
            Round(cmd: 6, label: "A", center: CGPoint(x: bc.x + d, y: bc.y), r: br, color: UIColor(red: 0.3, green: 0.75, blue: 0.4, alpha: 1)),
            Round(cmd: 8, label: "X", center: CGPoint(x: bc.x, y: bc.y - d), r: br, color: UIColor(red: 0.3, green: 0.55, blue: 0.95, alpha: 1)),
        ]
        let sh: CGFloat = 34, pw = 0.15 * w, top = Self.clusterTop(w, h)
        // L/R at the sides just above their clusters; Select/Start together at the bottom centre
        let ly = top - sh - 16 - 40, cw = 0.17 * w, by = h - m - 36
        pills = [
            (10, "L", CGRect(x: m, y: ly, width: pw, height: sh)),
            (11, "R", CGRect(x: w - m - pw, y: ly, width: pw, height: sh)),
            (4, "SELECT", CGRect(x: w / 2 - cw - 10, y: by, width: cw, height: 36)),
            (5, "START", CGRect(x: w / 2 + 10, y: by, width: cw, height: 36)),
        ]
        setNeedsDisplay()
    }

    // MARK: drawing
    override func draw(_ rect: CGRect) {
        guard let c = UIGraphicsGetCurrentContext() else { return }
        // d-pad
        let dp = UIBezierPath()
        let a = dpadR * 0.36, b = dpadR
        let p = dpadCenter
        dp.move(to: CGPoint(x: p.x - a, y: p.y - b)); dp.addLine(to: CGPoint(x: p.x + a, y: p.y - b))
        dp.addLine(to: CGPoint(x: p.x + a, y: p.y - a)); dp.addLine(to: CGPoint(x: p.x + b, y: p.y - a))
        dp.addLine(to: CGPoint(x: p.x + b, y: p.y + a)); dp.addLine(to: CGPoint(x: p.x + a, y: p.y + a))
        dp.addLine(to: CGPoint(x: p.x + a, y: p.y + b)); dp.addLine(to: CGPoint(x: p.x - a, y: p.y + b))
        dp.addLine(to: CGPoint(x: p.x - a, y: p.y + a)); dp.addLine(to: CGPoint(x: p.x - b, y: p.y + a))
        dp.addLine(to: CGPoint(x: p.x - b, y: p.y - a)); dp.addLine(to: CGPoint(x: p.x - a, y: p.y - a)); dp.close()
        UIColor(white: 0.2, alpha: 1).setFill(); dp.fill()
        UIColor(white: 0.45, alpha: 1).setStroke(); dp.lineWidth = 2; dp.stroke()
        for (cmd, dx, dy) in [(0, 0.0, -1.0), (1, 0, 1), (2, -1, 0), (3, 1, 0)] as [(Int, Double, Double)] {
            let tri = UIBezierPath()
            let cx = p.x + CGFloat(dx) * dpadR * 0.68, cy = p.y + CGFloat(dy) * dpadR * 0.68, s = dpadR * 0.14
            if dx == 0 { tri.move(to: CGPoint(x: cx, y: cy + CGFloat(dy) * s)); tri.addLine(to: CGPoint(x: cx - s, y: cy - CGFloat(dy) * s)); tri.addLine(to: CGPoint(x: cx + s, y: cy - CGFloat(dy) * s)) }
            else { tri.move(to: CGPoint(x: cx + CGFloat(dx) * s, y: cy)); tri.addLine(to: CGPoint(x: cx - CGFloat(dx) * s, y: cy - s)); tri.addLine(to: CGPoint(x: cx - CGFloat(dx) * s, y: cy + s)) }
            tri.close()
            (held.contains(cmd) ? UIColor.white : UIColor(white: 0.6, alpha: 1)).setFill(); tri.fill()
        }
        // round buttons
        for r in rounds {
            let on = held.contains(r.cmd)
            let rr = CGRect(x: r.center.x - r.r, y: r.center.y - r.r, width: r.r * 2, height: r.r * 2)
            (on ? r.color : r.color.withAlphaComponent(0.55)).setFill(); c.fillEllipse(in: rr)
            UIColor(white: 1, alpha: on ? 0.9 : 0.35).setStroke(); c.setLineWidth(2); c.strokeEllipse(in: rr)
            drawLabel(r.label, in: rr, size: r.r * 0.9)
        }
        for pl in pills {
            let on = held.contains(pl.cmd)
            let path = UIBezierPath(roundedRect: pl.rect, cornerRadius: pl.rect.height / 2)
            (on ? UIColor(white: 0.55, alpha: 1) : UIColor(white: 0.25, alpha: 1)).setFill(); path.fill()
            UIColor(white: 0.5, alpha: 1).setStroke(); path.lineWidth = 1.5; path.stroke()
            drawLabel(pl.label, in: pl.rect, size: pl.rect.height * 0.42)
        }
    }

    private func drawLabel(_ s: String, in r: CGRect, size: CGFloat) {
        let attrs: [NSAttributedString.Key: Any] = [.font: UIFont.systemFont(ofSize: size, weight: .heavy), .foregroundColor: UIColor.white]
        let sz = (s as NSString).size(withAttributes: attrs)
        (s as NSString).draw(at: CGPoint(x: r.midX - sz.width / 2, y: r.midY - sz.height / 2), withAttributes: attrs)
    }

    // MARK: hit testing
    private func commands(at pt: CGPoint) -> Set<Int> {
        var out = Set<Int>()
        let dx = pt.x - dpadCenter.x, dy = pt.y - dpadCenter.y
        let dist = hypot(dx, dy)
        if dist < dpadR * 1.25 && dist > dpadR * 0.16 {
            let ang = atan2(dy, dx)  // 0 = right, +pi/2 = down
            let sector = Int((ang / (.pi / 4)).rounded())  // -4...4 in 45° steps
            switch sector {
            case 0: out.insert(3)
            case 1: out.formUnion([3, 1])
            case 2: out.insert(1)
            case 3: out.formUnion([1, 2])
            case 4, -4: out.insert(2)
            case -3: out.formUnion([2, 0])
            case -2: out.insert(0)
            case -1: out.formUnion([0, 3])
            default: break
            }
        }
        for r in rounds where hypot(pt.x - r.center.x, pt.y - r.center.y) < r.r * 1.25 { out.insert(r.cmd) }
        for pl in pills where pl.rect.insetBy(dx: -10, dy: -10).contains(pt) { out.insert(pl.cmd) }
        return out
    }

    private func refreshHeld() {
        var now = Set<Int>()
        for (_, s) in touchCmds { now.formUnion(s) }
        var changed = false
        for c in now.subtracting(held) { ios_PushPad(Int32(c), 1); changed = true; haptic.impactOccurred(intensity: 0.6) }
        for c in held.subtracting(now) { ios_PushPad(Int32(c), 0); changed = true }
        held = now
        if changed { setNeedsDisplay() }
    }

    override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent?) {
        for t in touches { touchCmds[t] = commands(at: t.location(in: self)) }
        refreshHeld()
    }
    override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent?) {
        for t in touches { touchCmds[t] = commands(at: t.location(in: self)) }
        refreshHeld()
    }
    override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent?) {
        for t in touches { touchCmds[t] = nil }
        refreshHeld()
    }
    override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent?) { touchesEnded(touches, with: event) }
}
