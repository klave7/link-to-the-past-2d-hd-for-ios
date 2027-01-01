import UIKit

/// Bottom-screen companion, a port of the original Android `MinimapView`: the same menu-style chrome,
/// pixel art sheets generated from the game's own assets, world map with follow cam and pins,
/// dungeon floor maps, a big ITEMS / GEAR panel, the hearts + rings + counters sidebar and the
/// bottom tab bar. Everything is laid out on a 720-unit design grid (u = min(w, h) / 720).
final class MinimapView: UIView {
    // MARK: palette
    private static func rgb(_ r: Int, _ g: Int, _ b: Int, _ a: CGFloat = 1) -> UIColor {
        UIColor(red: CGFloat(r) / 255, green: CGFloat(g) / 255, blue: CGFloat(b) / 255, alpha: a)
    }
    private let gold = MinimapView.rgb(232, 194, 96), goldDark = MinimapView.rgb(122, 88, 30), outline = MinimapView.rgb(30, 22, 10)
    private let box = MinimapView.rgb(12, 12, 12), boxGreen = MinimapView.rgb(96, 200, 120), boxGold = MinimapView.rgb(224, 176, 60)
    private let stoneL = MinimapView.rgb(134, 142, 158), stoneD = MinimapView.rgb(44, 50, 62), stoneInset = MinimapView.rgb(38, 44, 56)
    private let plaque = MinimapView.rgb(88, 96, 112), plaqueSel = MinimapView.rgb(58, 108, 196)

    private enum Tab { case map, items, gear, settings }
    private enum Mode { case game, title, cinema }

    // MARK: state
    private var tab: Tab = .map
    private var u: CGFloat = 1
    private var link: CADisplayLink?
    private var sram = [UInt8](repeating: 0, count: 256)
    private var dungFlags = [UInt8](repeating: 0, count: 0x500)
    private var wholeMap = false
    private var armedRing = 0
    private var tapFlashSlot = -1, tapFlashUntil: CFTimeInterval = 0
    private var hudPrefApplied = false, featChecked = false
    private var lastOutdoor: (x: Int, y: Int, area: Int)?
    private var exitBuf: [Int32] = [0, 0, 0]

    private let noFloorSel = Int.min
    private var viewFloorSel = Int.min, viewFloorPalace = -1, viewFloorFrom = 0

    // pins
    private var pins: [(dark: Int, x: Int, y: Int)] = []
    private var mapViewR = CGRect.zero, mapZoomR = CGRect.zero
    private var mapOx: CGFloat = 0, mapOy: CGFloat = 0, mapScale: CGFloat = 1
    private var mapDarkWorld = false, mapLive = false

    // art
    private var mapLight: CGImage?, mapDark: CGImage?, icons: CGImage?, glyphs: CGImage?, letters: CGImage?, linkFace: CGImage?
    private var artReady = false
    private var iconRects: [String: CGRect] = [:], glyphRects: [String: CGRect] = [:], letterRects: [String: CGRect] = [:]
    private var crops: [String: CGImage] = [:]
    private var texMenu: CGImage?, texParch: CGImage?, texStone: CGImage?
    private struct Dungeon { var name: String; var basements: Int; var floors: Int; var boss: Int; var layout: [[UInt8]] }
    private var dungeons: [Dungeon]?

    // touch regions
    private var tabItemsR = CGRect.zero, tabGearR = CGRect.zero, tabMapR = CGRect.zero, tabSettingsR = CGRect.zero
    private var mapAreaR = CGRect.zero, yRingR = CGRect.zero, xRingR = CGRect.zero
    private var plaqueR: [(CGRect, Int)] = []
    private var gridX: CGFloat = 0, gridY: CGFloat = 0, gridCell: CGFloat = 0
    private var settingsRows: [CGRect] = []
    private var uiMode: Mode = .game

    // settings
    private var crt: Bool { UserDefaults.standard.bool(forKey: "scanlines") }
    private var hideHud: Bool {
        get { UserDefaults.standard.object(forKey: "hideTopHud") as? Bool ?? true }
        set { UserDefaults.standard.set(newValue, forKey: "hideTopHud"); SS_SetHudHidden(newValue) }
    }
    /// 0 = automatic (hidden while a controller is connected), 1 = always show, 2 = never show
    static var padMode: Int {
        get { UserDefaults.standard.integer(forKey: "padMode") }
        set { UserDefaults.standard.set(newValue, forKey: "padMode") }
    }
    var onSettingsChanged: (() -> Void)?

    private var touchStart: CGPoint?, touchMoved = false, longFired = false
    private var longTimer: Timer?

    private static let itemNames = ["bow", "boomerang", "hookshot", "bombs", "mushroom", "firerod", "icerod", "bombos", "ether", "quake",
                                    "torch", "hammer", "flute", "bugnet", "book", "bottle", "somaria", "byrna", "cape", "mirror"]
    private static let itemMax = [4, 2, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 3, 1, 1, 7, 1, 1, 1, 3]
    private static let dungeonNames = ["SEWERS", "HYRULE CASTLE", "EASTERN PALACE", "DESERT PALACE", "CASTLE TOWER", "SWAMP PALACE", "DARK PALACE",
                                       "MISERY MIRE", "SKULL WOODS", "ICE PALACE", "TOWER OF HERA", "THIEVES TOWN", "TURTLE ROCK", "GANONS TOWER"]
    private static let dungeonBoss = [15, 15, 200, 51, 32, 6, 90, 144, 41, 222, 7, 172, 164, 13]
    private static let dungeonBossPos = [-1, -1, 0x808, 8, 0, 8, 0x808, 8, 0x808, 0x800, 0x404, 0x808, 8, 8]
    private static let dotPalette = [0, 1, 2, 1]
    private static let pendantMarks = [(4, 3928, 1600), (2, 296, 3248), (1, 2160, 320)]
    private static let crystalMarks = [(2, 3960, 1600), (16, 1888, 3776), (64, 208, 320), (32, 384, 1888), (4, 3168, 3660), (1, 320, 3376), (8, 3800, 256)]

    // MARK: init
    override init(frame: CGRect) {
        super.init(frame: frame)
        backgroundColor = .black
        isOpaque = true
        isMultipleTouchEnabled = false
        loadManifests()
        loadPins()
        link = CADisplayLink(target: self, selector: #selector(tick))
        link?.preferredFramesPerSecond = 20
        link?.add(to: .main, forMode: .common)
    }
    required init?(coder: NSCoder) { fatalError() }
    deinit { link?.invalidate() }
    @objc private func tick() { setNeedsDisplay() }

    // MARK: assets
    private func resource(_ name: String, _ ext: String) -> URL? {
        Bundle.main.url(forResource: name, withExtension: ext) ?? Bundle.main.url(forResource: name, withExtension: ext, subdirectory: "secondscreen")
    }

    private func manifest(_ name: String, _ out: inout [String: CGRect]) {
        guard let url = resource(name, "json"), let d = try? Data(contentsOf: url),
              let j = try? JSONSerialization.jsonObject(with: d) as? [String: Any],
              let cell = j["cell"] as? Int, let map = j["map"] as? [String: [Int]] else { return }
        for (k, v) in map { out[k] = CGRect(x: v[0] * cell, y: v[1] * cell, width: cell, height: cell) }
    }

    private func loadManifests() {
        manifest("icons", &iconRects); manifest("glyphs", &glyphRects); manifest("letters", &letterRects)
        func tex(_ n: String) -> CGImage? { resource(n, "png").flatMap { UIImage(contentsOfFile: $0.path)?.cgImage } }
        texMenu = tex("tex_menu"); texParch = tex("tex_parchment"); texStone = tex("tex_stone")
    }

    private func image(_ px: [UInt32], _ w: Int, _ h: Int) -> CGImage? {
        var data = px
        let ctx = data.withUnsafeMutableBytes { raw in
            CGContext(data: raw.baseAddress, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
                      space: CGColorSpaceCreateDeviceRGB(),
                      bitmapInfo: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue)
        }
        return ctx?.makeImage()
    }

    private func tryLoadArt() -> Bool {
        var probe = [UInt8](repeating: 0, count: 200)
        if SS_GetDungeonLayout(0, &probe, 200) < 0 { return false }
        var map = [UInt32](repeating: 0, count: 512 * 512)
        guard SS_RenderWorldMap(&map, false) else { return false }
        mapLight = image(map, 512, 512)
        _ = SS_RenderWorldMap(&map, true); mapDark = image(map, 512, 512)
        var b = [UInt32](repeating: 0, count: 160 * 128); _ = SS_RenderIconSheet(&b); icons = image(b, 160, 128)
        b = [UInt32](repeating: 0, count: 96 * 32); _ = SS_RenderGlyphSheet(&b); glyphs = image(b, 96, 32)
        b = [UInt32](repeating: 0, count: 128 * 16); _ = SS_RenderLetterSheet(&b); letters = image(b, 128, 16)
        b = [UInt32](repeating: 0, count: 16 * 16); _ = SS_RenderLinkFace(&b, 0); linkFace = image(b, 16, 16)
        var ds: [Dungeon] = []
        for i in 0..<14 {
            var lay = [UInt8](repeating: 0, count: 200)
            let r = Int(SS_GetDungeonLayout(Int32(i), &lay, 200))
            if r < 0 { return false }
            let floors = r & 0xFF, base = (r >> 8) & 0xFF
            var layout: [[UInt8]] = []
            for f in 0..<floors { layout.append(Array(lay[f * 25..<(f * 25 + 25)])) }
            ds.append(Dungeon(name: Self.dungeonNames[i], basements: base, floors: floors, boss: Self.dungeonBoss[i], layout: layout))
        }
        dungeons = ds
        return true
    }

    // MARK: drawing primitives
    private var cg: CGContext { UIGraphicsGetCurrentContext()! }

    private func blit(_ img: CGImage, _ dst: CGRect, alpha: CGFloat = 1) {
        let c = cg
        c.saveGState(); c.interpolationQuality = .none; c.setAlpha(alpha)
        c.translateBy(x: dst.minX, y: dst.maxY); c.scaleBy(x: 1, y: -1)
        c.draw(img, in: CGRect(x: 0, y: 0, width: dst.width, height: dst.height))
        c.restoreGState()
    }

    private func sprite(_ sheet: CGImage?, _ key: String, _ src: CGRect?, _ x: CGFloat, _ y: CGFloat, _ s: CGFloat) {
        guard let sheet = sheet, let src = src else { return }
        let k = "\(key)\(src.origin.x),\(src.origin.y)"
        var piece = crops[k]
        if piece == nil { piece = sheet.cropping(to: src); crops[k] = piece }
        if let p = piece { blit(p, CGRect(x: x, y: y, width: src.width * s, height: src.height * s)) }
    }
    private func glyph(_ k: String, _ x: CGFloat, _ y: CGFloat, _ s: CGFloat) { sprite(glyphs, "g", glyphRects[k], x, y, s) }
    private func icon(_ k: String, _ x: CGFloat, _ y: CGFloat, _ s: CGFloat) { sprite(icons, "i", iconRects[k], x, y, s) }

    private func number(_ v: Int, _ digits: Int, _ x: CGFloat, _ y: CGFloat, _ s: CGFloat, yellow: Bool = false) {
        var v = v
        for i in stride(from: digits - 1, through: 0, by: -1) {
            glyph("digit\(v % 10)\(yellow ? "y" : "")", x + CGFloat(i) * 8 * s, y, s); v /= 10
        }
    }

    @discardableResult
    private func text(_ str: String, _ x: CGFloat, _ y: CGFloat, _ s: CGFloat) -> CGFloat {
        var cx = x
        for ch in str.uppercased() {
            if ch == " " { cx += 5 * s; continue }
            if ch.isASCII, let d = ch.wholeNumberValue, ch >= "0", ch <= "9" { glyph("digit\(d)", cx, y, s); cx += 8 * s; continue }
            sprite(letters, "l", letterRects[String(ch)], cx, y, s); cx += 8 * s
        }
        return cx - x
    }
    private func textWidth(_ str: String, _ s: CGFloat) -> CGFloat { str.reduce(0) { $0 + ($1 == " " ? 5 : 8) * s } }
    private func centered(_ str: String, cx: CGFloat, y: CGFloat, s: CGFloat) { text(str, cx - textWidth(str, s) / 2, y, s) }

    private func fillRR(_ r: CGRect, _ rad: CGFloat, _ c: UIColor) { c.setFill(); UIBezierPath(roundedRect: r, cornerRadius: rad).fill() }
    private func strokeRR(_ r: CGRect, _ rad: CGFloat, _ w: CGFloat, _ c: UIColor) {
        c.setStroke(); let p = UIBezierPath(roundedRect: r, cornerRadius: rad); p.lineWidth = w; p.stroke()
    }
    private func circle(_ cx: CGFloat, _ cy: CGFloat, _ r: CGFloat, fill: UIColor? = nil, stroke: UIColor? = nil, width: CGFloat = 1) {
        let p = UIBezierPath(ovalIn: CGRect(x: cx - r, y: cy - r, width: 2 * r, height: 2 * r))
        if let f = fill { f.setFill(); p.fill() }
        if let s = stroke { s.setStroke(); p.lineWidth = width; p.stroke() }
    }

    private func tile(_ r: CGRect, _ tex: CGImage?, fallback: UIColor) {
        guard let tex = tex else { fallback.setFill(); UIRectFill(r); return }
        let ts: CGFloat = max(1, (2 * u).rounded())
        let tw = CGFloat(tex.width) * ts, th = CGFloat(tex.height) * ts
        let c = cg; c.saveGState(); c.clip(to: r)
        var y = r.minY
        while y < r.maxY {
            var x = r.minX
            while x < r.maxX { blit(tex, CGRect(x: x, y: y, width: tw, height: th)); x += tw }
            y += th
        }
        c.restoreGState()
    }

    private func menuBox(_ r: CGRect, _ border: UIColor) {
        fillRR(r, 10 * u, box)
        strokeRR(r.insetBy(dx: 3 * u, dy: 3 * u), 8 * u, 4 * u, border)
        strokeRR(r.insetBy(dx: 7 * u, dy: 7 * u), 6 * u, 2 * u, UIColor(white: 1, alpha: 0.63))
        UIColor.white.setFill()
        let d = 3.5 * u
        for (x, y) in [(r.minX + 8 * u, r.minY + 8 * u), (r.maxX - 8 * u, r.minY + 8 * u), (r.minX + 8 * u, r.maxY - 8 * u), (r.maxX - 8 * u, r.maxY - 8 * u)] {
            UIBezierPath(ovalIn: CGRect(x: x - d, y: y - d, width: 2 * d, height: 2 * d)).fill()
        }
    }

    private func pixelArt(_ rows: [String], _ x: CGFloat, _ y: CGFloat, _ cell: CGFloat, _ color: UIColor) {
        color.setFill()
        for (ry, row) in rows.enumerated() {
            let chars = Array(row); var run = -1
            for rx in 0...chars.count {
                let on = rx < chars.count && chars[rx] == "#"
                if on && run < 0 { run = rx }
                if !on && run >= 0 {
                    UIRectFill(CGRect(x: x + CGFloat(run) * cell, y: y + CGFloat(ry) * cell, width: CGFloat(rx - run) * cell, height: cell)); run = -1
                }
            }
        }
    }

    // MARK: state helpers
    private func s(_ i: Int) -> Int { Int(sram[i]) }
    private func u16(_ i: Int) -> Int { s(i) | (s(i + 1) << 8) }
    private func bottleLevel() -> Int { let sel = s(0x4F); return sel > 0 ? min(s(0x5C + sel - 1), 7) : 0 }
    private func slotOwned(_ i: Int) -> Bool { (Self.itemNames[i] == "bottle" ? s(0x4F) : s(0x40 + i)) > 0 }

    // MARK: main draw
    override func draw(_ rect: CGRect) {
        let w = bounds.width, h = bounds.height
        u = min(w, h) / 720
        SS_ReadSram(&sram, 256); SS_ReadDungFlags(&dungFlags, 0x500)
        let linkX = Int(SS_GetLinkX()), linkY = Int(SS_GetLinkY())
        var area = Int(SS_GetArea())
        let indoors = SS_IsIndoors()
        let dungeonInfo = Int(SS_GetDungeon())
        let module = Int(SS_GetModule()) & 0xFF
        var lx = linkX, ly = linkY

        if !artReady { artReady = tryLoadArt() }
        if artReady && !hudPrefApplied { hudPrefApplied = true; SS_SetHudHidden(hideHud) }
        if artReady && !featChecked {
            featChecked = true
            if SS_GetFeatures() & 2 == 0 { SS_SetFeature(2, true) }
        }

        if module <= 0x05 { uiMode = .title } else if module == 0x12 || module == 0x14 || module == 0x17 || (0x18...0x1A).contains(module) { uiMode = .cinema } else { uiMode = .game }
        if module == 0x12 || module <= 0x05 { lastOutdoor = nil }
        let inHouse = uiMode == .game && indoors && (dungeonInfo & 0xFF) == 0xFF
        let special = uiMode == .game && !indoors && area >= 0x80
        var haveExit = false
        if (inHouse || special) && lastOutdoor == nil { haveExit = SS_GetIndoorExit(&exitBuf) }
        if (inHouse || special) && lastOutdoor == nil && !haveExit { uiMode = .cinema }
        if uiMode != .game || !artReady { drawCinema(w, h); return }

        var dungeonMode = indoors
        if !indoors && area < 0x80 && (module == 0x09 || module == 0x0B) {
            lastOutdoor = (linkX, linkY, area)
        } else if inHouse || special {
            dungeonMode = false
            if let l = lastOutdoor { lx = l.x; ly = l.y; area = l.area } else { lx = Int(exitBuf[0]); ly = Int(exitBuf[1]); area = Int(exitBuf[2]) }
        }
        if !dungeonMode { viewFloorSel = noFloorSel }

        tile(bounds, dungeonMode ? texStone : texMenu, fallback: UIColor(white: 0.1, alpha: 1))
        let tabH = 78 * u, sideW = 200 * u
        mapAreaR = CGRect(x: 10 * u, y: 10 * u, width: w - sideW - 14 * u, height: h - tabH - 14 * u)
        plaqueR = []; settingsRows = []
        yRingR = .zero; xRingR = .zero; mapLive = false; gridCell = 0

        switch tab {
        case .items: drawItems(mapAreaR)
        case .gear: drawGear(mapAreaR)
        case .settings: drawSettings(mapAreaR)
        case .map: dungeonMode ? drawDungeon(mapAreaR, lx, ly, area & 0xFF, dungeonInfo) : drawOverworld(mapAreaR, lx, ly, area)
        }
        drawSidebar(CGRect(x: w - sideW + 4 * u, y: 10 * u, width: sideW - 14 * u, height: h - tabH - 14 * u), dungeonMode)
        drawTabBar(w, h, tabH)
        if crt { drawScanlines(w, h) }
    }

    private func drawScanlines(_ w: CGFloat, _ h: CGFloat) {
        let p = max(2, (2 * u).rounded())
        UIColor(white: 0, alpha: 0.24).setFill()
        var y = p - 1
        while y < h { UIRectFill(CGRect(x: 0, y: y, width: w, height: 1)); y += p }
    }

    // MARK: cinema
    private func drawCinema(_ w: CGFloat, _ h: CGFloat) {
        UIColor.black.setFill(); UIRectFill(bounds)
        strokeRectLine(CGRect(x: 12 * u, y: 12 * u, width: w - 24 * u, height: h - 24 * u), 2 * u, goldDark)
        let t = CACurrentMediaTime()
        let pulse = CGFloat(sin(t * 1.5) * 0.5 + 0.5)
        let r = min(w, h) * 0.06, cx = w / 2, cy = h / 2, hb = r * 0.577
        let p = UIBezierPath()
        func tri(_ ax: CGFloat, _ ay: CGFloat) { p.move(to: CGPoint(x: ax, y: ay)); p.addLine(to: CGPoint(x: ax + hb, y: ay + r)); p.addLine(to: CGPoint(x: ax - hb, y: ay + r)); p.close() }
        tri(cx, cy - r); tri(cx - hb, cy); tri(cx + hb, cy)
        let a = (60 + 70 * pulse) / 255
        Self.rgb(252, 214, 88, a).setFill(); p.fill()
        goldDark.withAlphaComponent(a).setStroke(); p.lineWidth = 3 * u; p.stroke()
    }
    private func strokeRectLine(_ r: CGRect, _ w: CGFloat, _ c: UIColor) { c.setStroke(); let p = UIBezierPath(rect: r); p.lineWidth = w; p.stroke() }

    // MARK: overworld
    private func drawOverworld(_ r: CGRect, _ linkX: Int, _ linkY: Int, _ area: Int) {
        tile(r, texParch, fallback: Self.rgb(200, 180, 120))
        strokeRectLine(r.insetBy(dx: u, dy: u), 3 * u, goldDark)
        strokeRectLine(r.insetBy(dx: 4 * u, dy: 4 * u), 2 * u, gold)
        let m = r.insetBy(dx: 8 * u, dy: 8 * u)
        let dark = area & 0x40 != 0
        guard let map = dark ? mapDark : mapLight else { return }
        let px = 128 + CGFloat(linkX) / 4096 * 256, py = 128 + CGFloat(linkY) / 4096 * 256
        let c = cg; c.saveGState(); c.clip(to: m)
        var scale: CGFloat, ox: CGFloat, oy: CGFloat
        if wholeMap {
            scale = min(m.width, m.height) / 512
            ox = m.midX - 256 * scale; oy = m.midY - 256 * scale
        } else {
            scale = max(2.6 * u, min(m.width, m.height) / 230)
            let hw = m.width / scale / 2, hh = m.height / scale / 2
            let cxm = min(max(px, hw), 512 - hw), cym = min(max(py, hh), 512 - hh)
            ox = m.midX - cxm * scale; oy = m.midY - cym * scale
        }
        mapViewR = m; mapOx = ox; mapOy = oy; mapScale = scale; mapDarkWorld = dark; mapLive = true
        blit(map, CGRect(x: ox, y: oy, width: 512 * scale, height: 512 * scale))

        let marks = dark ? Self.crystalMarks : Self.pendantMarks
        let owned = s(dark ? 0x7A : 0x74)
        for mk in marks where owned & mk.0 == 0 {
            let mx = ox + (128 + CGFloat(mk.1) / 4096 * 256) * scale, my = oy + (128 + CGFloat(mk.2) / 4096 * 256) * scale
            let rr = 8 * u
            for (col, wd) in [(outline, 8 * u), (Self.rgb(224, 40, 32), 4.5 * u)] {
                col.setStroke(); let p = UIBezierPath(); p.lineWidth = wd
                p.move(to: CGPoint(x: mx - rr, y: my - rr)); p.addLine(to: CGPoint(x: mx + rr, y: my + rr))
                p.move(to: CGPoint(x: mx - rr, y: my + rr)); p.addLine(to: CGPoint(x: mx + rr, y: my - rr)); p.stroke()
            }
        }
        for pin in pins where (pin.dark != 0) == dark {
            drawPin(ox + (128 + CGFloat(pin.x) / 4096 * 256) * scale, oy + (128 + CGFloat(pin.y) / 4096 * 256) * scale, (wholeMap ? 0.8 : 1.1) * u)
        }
        let fx = ox + px * scale, fy = oy + py * scale
        let bob = CGFloat(sin(CACurrentMediaTime() / 0.3)) * 2 * u
        let fs = (wholeMap ? 1.2 : 1.6) * u * 2   // face sheet is 16px, the original scales it to 32 first
        if let face = linkFace { blit(face, CGRect(x: fx - 16 * fs / 2 * 1, y: fy - 16 * fs / 2 + bob, width: 16 * fs, height: 16 * fs)) }
        c.restoreGState()

        // zoom button
        let bs = 56 * u
        let z = CGRect(x: r.minX + 14 * u, y: r.minY + 14 * u, width: bs, height: bs)
        mapZoomR = z
        fillRR(z, 8 * u, box)
        strokeRR(z.insetBy(dx: 3 * u, dy: 3 * u), 6 * u, 3 * u, boxGold)
        UIColor.white.setFill()
        let arm = 14 * u, th = 5 * u
        UIRectFill(CGRect(x: z.midX - arm, y: z.midY - th / 2, width: 2 * arm, height: th))
        if wholeMap { UIRectFill(CGRect(x: z.midX - th / 2, y: z.midY - arm, width: th, height: 2 * arm)) }

        if pins.isEmpty {
            let hint = "HOLD TO PIN", hs = 1.8 * u, hw = textWidth(hint, hs)
            let b = CGRect(x: r.midX - hw / 2 - 12 * u, y: r.maxY - 44 * u, width: hw + 24 * u, height: 30 * u)
            fillRR(b, 6 * u, box); strokeRR(b, 6 * u, 2 * u, goldDark)
            text(hint, b.midX - hw / 2, b.midY - 4 * hs, hs)
        }
    }

    private static let pinArt = ["########", "########", "#######.", "######..", "#####...", "###.....", "##......", "##......", "##......", "##......", "##......", "##......"]
    private func drawPin(_ x: CGFloat, _ y: CGFloat, _ s: CGFloat) {
        let px = x - s, py = y - 12 * s
        for dy in -1...1 { for dx in -1...1 where dx != 0 || dy != 0 { pixelArt(Self.pinArt, px + CGFloat(dx) * s, py + CGFloat(dy) * s, s, outline) } }
        pixelArt(Self.pinArt, px, py, s, gold)
    }

    private var pinsURL: URL { URL(fileURLWithPath: String(cString: SDL_AndroidGetExternalStoragePath())).appendingPathComponent("map_pins.txt") }
    private func loadPins() {
        guard let t = try? String(contentsOf: pinsURL, encoding: .utf8) else { return }
        for line in t.split(separator: "\n") where pins.count < 20 {
            let p = line.split(separator: ",").compactMap { Int($0.trimmingCharacters(in: .whitespaces)) }
            if p.count == 3, (0...1).contains(p[0]), (0..<4096).contains(p[1]), (0..<4096).contains(p[2]) { pins.append((p[0], p[1], p[2])) }
        }
    }
    private func savePins() {
        try? pins.map { "\($0.dark),\($0.x),\($0.y)" }.joined(separator: "\n").write(to: pinsURL, atomically: true, encoding: .utf8)
    }
    private func togglePin(_ p: CGPoint) -> Bool {
        if !mapLive || !mapViewR.contains(p) || mapZoomR.contains(p) { return false }
        let dark = mapDarkWorld ? 1 : 0, hit = 26 * u
        for (i, pin) in pins.enumerated() where pin.dark == dark {
            let sx = mapOx + (128 + CGFloat(pin.x) / 4096 * 256) * mapScale, sy = mapOy + (128 + CGFloat(pin.y) / 4096 * 256) * mapScale
            if abs(sx - p.x) <= hit && abs(sy - p.y) <= hit { pins.remove(at: i); savePins(); return true }
        }
        if pins.count >= 20 { return false }
        let wx = Int(((p.x - mapOx) / mapScale - 128) / 256 * 4096), wy = Int(((p.y - mapOy) / mapScale - 128) / 256 * 4096)
        guard (0..<4096).contains(wx), (0..<4096).contains(wy) else { return false }
        pins.append((dark, wx, wy)); savePins(); return true
    }

    // MARK: dungeon
    private func dungFlag(_ room: Int) -> Int {
        let off = room * 2
        return off + 1 < dungFlags.count ? Int(dungFlags[off]) | (Int(dungFlags[off + 1]) << 8) : 0
    }

    private func drawDungeon(_ r: CGRect, _ linkX: Int, _ linkY: Int, _ room: Int, _ dungeonInfo: Int) {
        let palace = dungeonInfo & 0xFF
        let floor = Int(Int8(truncatingIfNeeded: dungeonInfo >> 8))
        let d = (dungeons != nil && palace < dungeons!.count) ? dungeons![palace] : nil

        let bs = 3 * u, name = d?.name ?? "DUNGEON", tw = textWidth(name, bs)
        let bx = r.midX - tw / 2, by = r.minY + 20 * u
        let nb = CGRect(x: bx - 20 * u, y: by - 9 * u, width: tw + 40 * u, height: 8 * bs + 18 * u)
        fillRR(nb, 8 * u, stoneInset); strokeRR(nb, 8 * u, 2 * u, stoneL)
        text(name, bx, by, bs)
        guard let d = d else { return }

        if viewFloorSel != noFloorSel && (viewFloorPalace != palace || viewFloorFrom != floor) { viewFloorSel = noFloorSel }
        var li = (viewFloorSel != noFloorSel ? viewFloorSel : floor) + d.basements
        li = max(0, min(li, d.floors - 1))
        let viewFloor = li - d.basements

        let ph = 50 * u, pw = 100 * u, pgap = 8 * u, px0 = r.minX + 24 * u
        var py0 = r.minY + 78 * u
        for f in stride(from: d.floors - 1, through: 0, by: -1) {
            let fl = f - d.basements
            if plaqueR.count >= 10 { break }
            let pr = CGRect(x: px0, y: py0, width: pw, height: ph)
            plaqueR.append((pr, fl))
            let sel = fl == viewFloor
            fillRR(pr, 6 * u, sel ? plaqueSel : plaque)
            strokeRR(pr, 6 * u, 2 * u, sel ? Self.rgb(160, 200, 255) : (fl == floor ? gold : stoneL))
            let label = fl >= 0 ? "\(fl + 1)F" : "B\(-fl)"
            text(label, pr.midX - textWidth(label, 2 * u) / 2 + 8 * u, pr.midY - 8 * u, 2 * u)
            if fl == floor, let face = linkFace { blit(face, CGRect(x: pr.minX + 4 * u, y: pr.midY - 13 * u, width: 16 * 0.85 * u * 2, height: 16 * 0.85 * u * 2)) }
            py0 += ph + pgap
        }

        let inset = 20 * u
        var mx0 = px0 + pw + 28 * u, my0 = r.minY + 74 * u
        let availW = r.maxX - inset - mx0, availH = r.maxY - inset - my0
        let msize = max(10, min(availW, availH))
        mx0 += (availW - msize) / 2; my0 += (availH - msize) / 2
        let mp = CGRect(x: mx0, y: my0, width: msize, height: msize)
        fillRR(mp, 10 * u, stoneInset); strokeRR(mp, 10 * u, 3 * u, stoneD)

        let lay = d.layout[li]
        let cell = (msize - 24 * u) / 5
        let gx = mp.minX + 12 * u, gy = mp.minY + 12 * u
        var fb = [UInt32](repeating: 0, count: 80 * 80)
        guard SS_RenderDungeonFloor(Int32(palace), Int32(li), &fb), let floorImg = image(fb, 80, 80) else { return }
        blit(floorImg, CGRect(x: gx, y: gy, width: 5 * cell, height: 5 * cell))

        var ib = [UInt32](repeating: 0, count: 32 * 8)
        let icons = SS_RenderMapIcons(Int32(palace), &ib)
        let iconImg = icons ? image(ib, 32, 8) : nil
        let hasCompass = u16(0x64) & (0x8000 >> palace) != 0
        let frame = Int(CACurrentMediaTime() * 60)
        let ms = cell / 16
        func mapIcon(_ idx: Int, _ sx: CGFloat, _ sy: CGFloat) {
            guard let img = iconImg, let piece = img.cropping(to: CGRect(x: idx * 8, y: 0, width: 8, height: 8)) else { return }
            blit(piece, CGRect(x: sx, y: sy, width: 8 * ms, height: 8 * ms))
        }
        for i in 0..<25 {
            let v = Int(lay[i]); if v == 0x0F { continue }
            let x = gx + CGFloat(i % 5) * cell, y = gy + CGFloat(i / 5) * cell
            let isCur = v == (room & 0xFF) && viewFloor == floor
            if icons && hasCompass && palace >= 2 && v == d.boss && dungFlag(v) & 0x800 == 0 && (frame & 0xF) < 10 {
                let pos = Self.dungeonBossPos[palace]
                mapIcon(3, x + CGFloat(pos >> 8) * ms, y + CGFloat(pos & 0xFF) * ms)
            }
            if isCur {
                gold.setStroke()
                let p = UIBezierPath(); p.lineWidth = 3 * u
                let inn = 1.5 * u, len = cell * 0.28
                let x0 = x + inn, y0 = y + inn, x1 = x + cell - inn, y1 = y + cell - inn
                p.move(to: CGPoint(x: x0 - inn, y: y0)); p.addLine(to: CGPoint(x: x0 + len, y: y0))
                p.move(to: CGPoint(x: x0, y: y0 - inn)); p.addLine(to: CGPoint(x: x0, y: y0 + len))
                p.move(to: CGPoint(x: x1 + inn, y: y0)); p.addLine(to: CGPoint(x: x1 - len, y: y0))
                p.move(to: CGPoint(x: x1, y: y0 - inn)); p.addLine(to: CGPoint(x: x1, y: y0 + len))
                p.move(to: CGPoint(x: x0 - inn, y: y1)); p.addLine(to: CGPoint(x: x0 + len, y: y1))
                p.move(to: CGPoint(x: x0, y: y1 + inn)); p.addLine(to: CGPoint(x: x0, y: y1 - len))
                p.move(to: CGPoint(x: x1 + inn, y: y1)); p.addLine(to: CGPoint(x: x1 - len, y: y1))
                p.move(to: CGPoint(x: x1, y: y1 + inn)); p.addLine(to: CGPoint(x: x1, y: y1 - len))
                p.stroke()
                if icons {
                    let pal = Self.dotPalette[(frame >> 2) & 3]
                    mapIcon(pal, x + CGFloat(((linkX & 0x1E0) >> 5) - 3) * ms, y + CGFloat(((linkY & 0x1E0) >> 5) - 3) * ms)
                }
            }
        }
    }

    // MARK: sidebar
    private func heartKey(_ i: Int, _ cur: Int) -> String {
        i < (cur >> 3) ? "heart_full" : (i == (cur >> 3) && (cur & 7) >= 4 ? "heart_half" : "heart_empty")
    }

    private func drawSidebar(_ r: CGRect, _ dungeonMode: Bool) {
        let x = r.minX, y = r.minY, w = r.width, h = r.height
        let cap = min(s(0x6C) >> 3, 20), cur = s(0x6D)
        let hs = min(28 * u, (w - 6 * u) / 5)
        let hy = y + 6 * u
        let hx0 = x + (w - CGFloat(min(cap, 5)) * hs) / 2
        for i in 0..<cap { glyph(heartKey(i, cur), hx0 + CGFloat(i % 5) * hs, hy + CGFloat(i / 5) * hs, (hs - 2 * u) / 8) }
        let rows = max((cap + 4) / 5, 1)

        let barH = 18 * u, half = s(0x7B) >= 1
        let my = hy + CGFloat(rows) * hs + 6 * u + (half ? 18 * u : 0)
        if half {
            let ts = 2 * u, tx = x + (w - 22 * ts) / 2, ty = my - 20 * u
            text("1", tx, ty, ts); text("2", tx + 14 * ts, ty, ts)
            UIColor.black.setFill()
            for k in 0..<5 { UIRectFill(CGRect(x: tx + CGFloat(8 + k) * ts, y: ty + CGFloat(5 - 2 * k) * ts, width: 3 * ts, height: 4 * ts)) }
            UIColor.white.setFill()
            for k in 0..<5 { UIRectFill(CGRect(x: tx + CGFloat(9 + k) * ts, y: ty + CGFloat(6 - 2 * k) * ts, width: ts, height: 2 * ts)) }
        }
        let magic = min(s(0x6E), 128)
        let bar = CGRect(x: x + 16 * u, y: my, width: w - 32 * u, height: barH)
        fillRR(bar, 5 * u, box)
        if magic > 0 {
            fillRR(CGRect(x: x + 19 * u, y: my + 3 * u, width: (w - 38 * u) * CGFloat(magic) / 128, height: barH - 6 * u), 3 * u, Self.rgb(72, 208, 72))
        }
        strokeRR(bar, 5 * u, 2.5 * u, goldDark)

        // counters chip
        let sc = 3 * u, showKeys = dungeonMode && s(0x6F) != 0xFF
        let chipH = (showKeys ? 40 : 30) * sc + 20 * u
        let cy = y + h - chipH
        menuBox(CGRect(x: x, y: cy, width: w, height: chipH), boxGreen)
        var ry = cy + 12 * u
        let ix = x + 10 * u, ne = x + w - 10 * u
        glyph("rupee", ix + 4 * sc, ry, sc)
        number(min(u16(0x62), 9999), 4, ne - 32 * sc, ry, sc)
        let bombCaps = [10, 15, 20, 25, 30, 35, 40, 50], arrowCaps = [30, 35, 40, 45, 50, 55, 60, 70]
        let bombsMax = s(0x43) >= bombCaps[s(0x70) & 7], arrowsMax = s(0x77) >= arrowCaps[s(0x71) & 7]
        ry += 10 * sc
        glyph("bomb0", ix, ry, sc); glyph("bomb1", ix + 8 * sc, ry, sc)
        number(s(0x43), 2, ne - 16 * sc, ry, sc, yellow: bombsMax)
        ry += 10 * sc
        glyph("arrow0", ix, ry, sc); glyph("arrow1", ix + 8 * sc, ry, sc)
        number(s(0x77), 2, ne - 16 * sc, ry, sc, yellow: arrowsMax)
        if showKeys { ry += 10 * sc; glyph("key", ix + 4 * sc, ry, sc); number(s(0x6F), 1, ne - 8 * sc, ry, sc) }

        // Y / X rings
        let vb = my + barH, cyS = y + h - 140 * u, rcy = (vb + cyS) / 2
        let ringR = max(8, min(min(44 * u, w / 2 - 12 * u), (cyS - vb) / 4 - 8 * u))
        let rcx = x + w / 2
        let cyY = rcy - ringR - 6 * u, cyX = rcy + ringR + 6 * u
        yRingR = CGRect(x: rcx - ringR, y: cyY - ringR, width: 2 * ringR, height: 2 * ringR)
        xRingR = CGRect(x: rcx - ringR, y: cyX - ringR, width: 2 * ringR, height: 2 * ringR)
        if armedRing != 0 {
            let t = CACurrentMediaTime().truncatingRemainder(dividingBy: 2.4) / 2.4
            let a = (30 + 100 * (sin(t * 2 * .pi) * 0.5 + 0.5)) / 255
            circle(rcx, armedRing == 1 ? cyY : cyX, ringR + 6 * u, stroke: Self.rgb(232, 194, 96, CGFloat(a)), width: 5 * u)
        }
        itemRing(rcx, cyY, ringR, Int(SS_GetEquippedSlot()), "Y")
        itemRing(rcx, cyX, ringR, Int(SS_GetEquippedSlotX()), "X")
    }

    private func itemRing(_ cx: CGFloat, _ cy: CGFloat, _ r: CGFloat, _ slot: Int, _ label: String) {
        circle(cx, cy, r, fill: box)
        circle(cx, cy, r, stroke: goldDark, width: 6 * u)
        circle(cx, cy, r - 3 * u, stroke: gold, width: 2.5 * u)
        if slot >= 1 && slot <= 20 {
            let i = slot - 1, name = Self.itemNames[i]
            let lv = min(max(name == "bottle" ? bottleLevel() : s(0x40 + i), 0), Self.itemMax[i])
            let isz = r / 13.2
            if lv > 0 { icon("\(name)_\(lv)", cx - 8 * isz, cy - 8 * isz, isz) }
        }
        let bx = cx + r * 0.71, by = cy - r * 0.71
        circle(bx, by, 12 * u, fill: box); circle(bx, by, 12 * u, stroke: gold, width: 2 * u)
        text(label, bx - 8 * u, by - 8 * u, 2 * u)
    }

    // MARK: tab bar
    private static let cogArt = [".###.....", "#########", ".###.....", ".....###.", "#########", ".....###.", "..###....", "#########", "..###...."]

    private func drawTabBar(_ w: CGFloat, _ h: CGFloat, _ tabH: CGFloat) {
        let bh = 64 * u, y = h - bh - 8 * u
        tabSettingsR = CGRect(x: w - 8 * u - bh, y: y, width: bh, height: bh)
        let x0 = 8 * u, xr = tabSettingsR.minX - 8 * u, gap = 8 * u
        let bw = (xr - x0 - 2 * gap) / 3
        tabGearR = CGRect(x: x0, y: y, width: bw, height: bh)
        tabMapR = CGRect(x: x0 + bw + gap, y: y, width: bw, height: bh)
        tabItemsR = CGRect(x: x0 + 2 * (bw + gap), y: y, width: bw, height: bh)
        tabButton(tabGearR, "GEAR", tab == .gear); tabButton(tabMapR, "MAP", tab == .map)
        tabButton(tabItemsR, "ITEMS", tab == .items); tabButton(tabSettingsR, nil, tab == .settings)
        let cell = 2 * (bh * 0.28) / 9
        pixelArt(Self.cogArt, tabSettingsR.midX - 4.5 * cell, tabSettingsR.midY - 4.5 * cell, cell, .white)
    }

    private func tabButton(_ r: CGRect, _ label: String?, _ active: Bool) {
        fillRR(r, 10 * u, active ? Self.rgb(40, 34, 12) : box)
        strokeRR(r.insetBy(dx: 3 * u, dy: 3 * u), 8 * u, 4 * u, active ? gold : boxGold)
        if let l = label { let sc = 3 * u; text(l, r.midX - textWidth(l, sc) / 2, r.midY - 4 * sc, sc) }
    }

    // MARK: items
    private func drawItems(_ r: CGRect) {
        menuBox(r, boxGreen)
        centered("ITEMS", cx: r.midX, y: r.minY + 18 * u, s: 3 * u)
        let cell = max(10, min((r.width - 70 * u) / 5, (r.height - 100 * u) / 4))
        gridCell = cell
        gridX = r.midX - cell * 2.5
        gridY = r.minY + 40 * u + (r.height - 40 * u - 4 * cell) / 2
        let equipped = Int(SS_GetEquippedSlot()), equippedX = Int(SS_GetEquippedSlotX())
        let pulseSlot = armedRing == 2 ? equippedX : equipped
        let pt = CACurrentMediaTime().truncatingRemainder(dividingBy: 2.4) / 2.4
        let pulseA = CGFloat((15 + 65 * (sin(pt * 2 * .pi) * 0.5 + 0.5)) / 255)
        for i in 0..<20 {
            let x = gridX + CGFloat(i % 5) * cell, y = gridY + CGFloat(i / 5) * cell
            let d = CGRect(x: x + 4 * u, y: y + 4 * u, width: cell - 8 * u, height: cell - 8 * u)
            if i + 1 == equipped { fillRR(d, 10 * u, Self.rgb(46, 40, 16)); strokeRR(d, 10 * u, 4 * u, gold) }
            if i + 1 == equippedX {
                if i + 1 != equipped { fillRR(d, 10 * u, Self.rgb(16, 30, 46)) }
                strokeRR(d.insetBy(dx: 6 * u, dy: 6 * u), 8 * u, 4 * u, Self.rgb(120, 190, 255))
            }
            if i + 1 == pulseSlot { fillRR(d, 10 * u, Self.rgb(255, 235, 160, pulseA)) }
            if i == tapFlashSlot && CACurrentMediaTime() < tapFlashUntil { fillRR(d, 10 * u, Self.rgb(255, 235, 160, 0.35)) }
            let name = Self.itemNames[i]
            var lv = name == "bottle" ? bottleLevel() : s(0x40 + i)
            if lv > 0 {
                lv = min(lv, Self.itemMax[i])
                let isz = max(1.5 * u, min(6 * u, (cell - 24 * u) / 16))
                icon("\(name)_\(lv)", x + (cell - 16 * isz) / 2, y + (cell - 16 * isz) / 2, isz)
            }
            if i + 1 == equipped { text("Y", x + cell - 20 * u, y + 8 * u, 1.6 * u) }
            if i + 1 == equippedX { text("X", x + cell - 20 * u, y + cell - 22 * u, 1.6 * u) }
        }
    }

    // MARK: gear
    private func swKey(_ prefix: String, _ off: Int, _ mx: Int) -> String? {
        let v = s(off); return v == 0 || v == 0xFF ? nil : prefix + "\(min(v, mx))"
    }

    private func slotBg(_ x: CGFloat, _ y: CGFloat, _ size: CGFloat) {
        let r = CGRect(x: x, y: y, width: size, height: size)
        fillRR(r, 10 * u, UIColor(white: 30 / 255, alpha: 1)); strokeRR(r, 10 * u, 2.5 * u, UIColor(white: 70 / 255, alpha: 1))
    }

    private func drawGear(_ r: CGRect) {
        menuBox(r, boxGold)
        centered("GEAR", cx: r.midX, y: r.minY + 18 * u, s: 3 * u)
        let H = r.height, x0 = r.minX + 56 * u, step = (r.width - 112 * u) / 7
        let sc = max(1, min(4 * u, (step - 24 * u) / 16))
        let y0 = r.minY + 0.14 * H
        let gear: [String?] = [
            swKey("sword_", 0x59, 4), swKey("shield_", 0x5A, 3), "armor_\(min(s(0x5B), 2))",
            s(0x54) > 0 ? "gloves_\(min(s(0x54), 2))" : nil, s(0x55) > 0 ? "boots_1" : nil,
            s(0x56) > 0 ? "flippers_1" : nil, s(0x57) > 0 ? "moonpearl_1" : nil,
        ]
        for (i, g) in gear.enumerated() {
            let x = x0 + CGFloat(i) * step + (step - 16 * sc) / 2
            slotBg(x - 8 * u, y0 - 8 * u, 16 * sc + 16 * u)
            if let g = g { icon(g, x, y0, sc) }
        }
        let y1 = y0 + 16 * sc + 0.115 * H
        text("BOTTLES", x0, y1 - 40 * u, 2.4 * u)
        for i in 0..<4 {
            let x = x0 + CGFloat(i) * step + (step - 16 * sc) / 2
            slotBg(x - 8 * u, y1 - 8 * u, 16 * sc + 16 * u)
            let lv = min(s(0x5C + i), 7); if lv > 0 { icon("bottle_\(lv)", x, y1, sc) }
        }
        let px = x0 + 4.3 * step, rightW = r.maxX - 20 * u - px
        text("PENDANTS", px, y1 - 40 * u, 2.4 * u)
        let pend = s(0x74), pbit = [4, 2, 1]
        let pcol = [Self.rgb(64, 200, 88), Self.rgb(70, 110, 240), Self.rgb(230, 60, 60)]
        for i in 0..<3 {
            let cx = px + CGFloat(i) * 66 * u + 24 * u, cy = y1 + 30 * u
            circle(cx, cy, 22 * u, fill: pend & pbit[i] != 0 ? pcol[i] : UIColor(white: 34 / 255, alpha: 1))
            circle(cx, cy, 22 * u, stroke: goldDark, width: 4 * u)
        }
        let cyC = y1 + 0.14 * H
        text("CRYSTALS", px, cyC, 2.4 * u)
        let cs = min(40 * u, rightW / 7), nOwned = (s(0x7A) & 0x7F).nonzeroBitCount
        for i in 0..<7 {
            let cx = px + CGFloat(i) * cs + 14 * u, cy = cyC + 52 * u, got = i < nOwned
            let o = CGRect(x: cx - 13 * u, y: cy - 18 * u, width: 26 * u, height: 36 * u)
            (got ? Self.rgb(110, 160, 255) : UIColor(white: 34 / 255, alpha: 1)).setFill(); UIBezierPath(ovalIn: o).fill()
            (got ? Self.rgb(200, 224, 255) : stoneD).setStroke(); let p = UIBezierPath(ovalIn: o); p.lineWidth = 3 * u; p.stroke()
        }
        let y2 = y1 + 16 * sc + 0.14 * H
        text("LIFE", x0, y2 - 40 * u, 2.4 * u)
        let cap = min(s(0x6C) >> 3, 20), cur = s(0x6D)
        let hs = min(38 * u, (px - x0 - 24 * u) / 10), hg = hs * 4 / 38
        for i in 0..<cap { glyph(heartKey(i, cur), x0 + CGFloat(i % 10) * hs, y2 + CGFloat(i / 10) * hs, hg) }
        let y3 = y2 + 2 * hs + 20 * u
        text("MAGIC", x0, y3, 2.4 * u)
        if s(0x7B) >= 1 { for i in 0..<3 { glyph("half\(i)", x0 + 100 * u + CGFloat(i) * 16 * u, y3 + 2 * u, 2 * u) } }
        let magic = min(s(0x6E), 128)
        let barL = x0 + 150 * u, barR = px - 24 * u
        let bar = CGRect(x: barL, y: y3 - 2 * u, width: max(10, barR - barL), height: 24 * u)
        fillRR(bar, 6 * u, UIColor(white: 30 / 255, alpha: 1))
        if magic > 0 { fillRR(CGRect(x: barL + 4 * u, y: y3 + 2 * u, width: (bar.width - 8 * u) * CGFloat(magic) / 128, height: 16 * u), 4 * u, Self.rgb(72, 208, 72)) }
        strokeRR(bar, 6 * u, 3 * u, goldDark)

        let cgs = max(1, min(4 * u, rightW / 78)), ax0 = px + 44 * cgs, yc = cyC + 100 * u
        let bombsMax = s(0x43) >= [10, 15, 20, 25, 30, 35, 40, 50][s(0x70) & 7]
        let arrowsMax = s(0x77) >= [30, 35, 40, 45, 50, 55, 60, 70][s(0x71) & 7]
        glyph("bomb0", px, yc, cgs); glyph("bomb1", px + 8 * cgs, yc, cgs)
        number(s(0x43), 2, px + 18 * cgs, yc, cgs, yellow: bombsMax)
        glyph("arrow0", ax0, yc, cgs); glyph("arrow1", ax0 + 8 * cgs, yc, cgs)
        number(s(0x77), 2, ax0 + 18 * cgs, yc, cgs, yellow: arrowsMax)
        let yp = yc + 50 * u
        glyph("heart_full", px, yp, 4 * u)
        let pieces = s(0x6B) & 3
        for i in 0..<4 {
            let g = CGRect(x: px + 48 * u + CGFloat(i) * 30 * u, y: yp + 4 * u, width: 20 * u, height: 20 * u)
            fillRR(g, 5 * u, i < pieces ? Self.rgb(235, 80, 80) : Self.rgb(40, 34, 30)); strokeRR(g, 5 * u, 2.5 * u, goldDark)
        }
    }

    // MARK: settings (trimmed version of the original list)
    private func drawSettings(_ r: CGRect) {
        menuBox(r, boxGold)
        centered("SETTINGS", cx: r.midX, y: r.minY + 18 * u, s: 3 * u)
        let padNames = ["AUTO", "ON", "OFF"]
        let rows: [(String, String)] = [
            ("TOUCH PAD", padNames[Self.padMode]),
            ("HIDE TOP HUD", hideHud ? "ON" : "OFF"),
            ("SCANLINES", crt ? "ON" : "OFF"),
            ("WIDESCREEN", SS_IsWidescreen() ? "ON" : "OFF"),
        ]
        let rh = min(64 * u, (r.height - 90 * u) / 5), gap = 10 * u
        var y = r.minY + 56 * u
        for (label, value) in rows {
            let rr = CGRect(x: r.minX + 28 * u, y: y, width: r.width - 56 * u, height: rh)
            settingsRows.append(rr)
            fillRR(rr, 8 * u, UIColor(white: 24 / 255, alpha: 1)); strokeRR(rr, 8 * u, 2 * u, goldDark)
            text(label, rr.minX + 16 * u, rr.midY - 8 * u, 2.4 * u)
            text(value, rr.maxX - 16 * u - textWidth(value, 2.4 * u), rr.midY - 8 * u, 2.4 * u)
            y += rh + gap
        }
        let note = ControllerMonitor.connected ? "CONTROLLER CONNECTED" : "NO CONTROLLER"
        centered(note, cx: r.midX, y: r.maxY - 30 * u, s: 1.8 * u)
    }

    private func settingsTap(_ i: Int) {
        switch i {
        case 0: Self.padMode = (Self.padMode + 1) % 3; onSettingsChanged?()
        case 1: hideHud.toggle()
        case 2: UserDefaults.standard.set(!crt, forKey: "scanlines")
        default:
            let on = !SS_IsWidescreen()
            SS_SetWidescreen(on)
            setIni("ExtendedAspectRatio", on ? "16:9" : "4:3")
        }
    }

    /// Persist a `Key = value` line in the engine's zelda3.ini so the choice survives a restart.
    private func setIni(_ key: String, _ value: String) {
        let url = URL(fileURLWithPath: String(cString: SDL_AndroidGetExternalStoragePath())).appendingPathComponent("zelda3.ini")
        guard let text = try? String(contentsOf: url, encoding: .utf8) else { return }
        var lines = text.components(separatedBy: "\n")
        if let i = lines.firstIndex(where: { $0.hasPrefix(key) && $0.dropFirst(key.count).trimmingCharacters(in: .whitespaces).hasPrefix("=") }) {
            lines[i] = "\(key) = \(value)"
            try? lines.joined(separator: "\n").write(to: url, atomically: true, encoding: .utf8)
        }
    }

    // MARK: touch
    override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent?) {
        guard let t = touches.first else { return }
        let p = t.location(in: self)
        touchStart = p; touchMoved = false; longFired = false
        longTimer?.invalidate()
        longTimer = Timer.scheduledTimer(withTimeInterval: 0.5, repeats: false) { [weak self] _ in
            guard let self = self, self.tab == .map, self.mapAreaR.contains(p), !self.touchMoved else { return }
            if self.togglePin(p) { self.longFired = true; UIImpactFeedbackGenerator(style: .medium).impactOccurred() }
        }
    }
    override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent?) {
        guard let t = touches.first, let s = touchStart else { return }
        let p = t.location(in: self)
        if abs(p.x - s.x) > 18 * u || abs(p.y - s.y) > 18 * u { touchMoved = true; longTimer?.invalidate() }
    }
    override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent?) { longTimer?.invalidate(); touchStart = nil }
    override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent?) {
        longTimer?.invalidate()
        guard let t = touches.first, touchStart != nil, !touchMoved, !longFired else { touchStart = nil; return }
        touchStart = nil
        handleTap(t.location(in: self))
    }

    private func leaveSub() { armedRing = 0 }

    private func handleTap(_ p: CGPoint) {
        if uiMode != .game { return }
        if tabItemsR.contains(p) { tab = tab == .items ? .map : .items; leaveSub(); return }
        if tabMapR.contains(p) { tab = .map; leaveSub(); return }
        if tabGearR.contains(p) { tab = tab == .gear ? .map : .gear; leaveSub(); return }
        if tabSettingsR.contains(p) { tab = tab == .settings ? .map : .settings; leaveSub(); return }
        if tab == .settings {
            for (i, rr) in settingsRows.enumerated() where rr.contains(p) { settingsTap(i); return }
            return
        }
        if yRingR.contains(p) { if tab == .items { armedRing = armedRing == 1 ? 0 : 1 }; return }
        if xRingR.contains(p) { if tab == .items { armedRing = armedRing == 2 ? 0 : 2 }; return }
        if tab == .items && gridCell > 0 {
            let col = Int((p.x - gridX) / gridCell), row = Int((p.y - gridY) / gridCell)
            if p.x >= gridX && p.y >= gridY && (0...4).contains(col) && (0...3).contains(row) {
                let i = row * 5 + col
                if slotOwned(i) {
                    if armedRing == 2 { SS_AssignSlotX(Int32(i + 1)) } else { SS_EquipSlot(Int32(i + 1)) }
                    armedRing = 0; tapFlashSlot = i; tapFlashUntil = CACurrentMediaTime() + 0.25
                }
            }
            return
        }
        if tab == .map {
            for (rr, fl) in plaqueR where rr.contains(p) {
                let dinfo = Int(SS_GetDungeon()), floor = Int(Int8(truncatingIfNeeded: dinfo >> 8))
                if fl == floor { viewFloorSel = noFloorSel } else { viewFloorSel = fl; viewFloorPalace = dinfo & 0xFF; viewFloorFrom = floor }
                return
            }
            if mapAreaR.contains(p) { wholeMap.toggle() }
        }
    }
}
