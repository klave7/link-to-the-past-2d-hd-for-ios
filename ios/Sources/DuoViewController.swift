import UIKit

/// A view whose backing layer is a CAMetalLayer that ANGLE (EGL on Metal) renders into.
final class GameView: UIView {
    override class var layerClass: AnyClass { CAMetalLayer.self }
    var metalLayer: CAMetalLayer { layer as! CAMetalLayer }
}

/// iPhone Duo "open" portrait layout: the top half is the game, the bottom half the companion screen.
final class DuoViewController: UIViewController {
    let gameView = GameView()
    let companion = CompanionView()
    private var engineStarted = false
    private var importView: ImportView?

    override var prefersStatusBarHidden: Bool { true }
    override var prefersHomeIndicatorAutoHidden: Bool { true }

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = .black
        gameView.backgroundColor = .black
        view.addSubview(gameView)
        view.addSubview(companion)
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        let b = view.bounds
        let half = (b.height / 2).rounded(.down)
        gameView.frame = CGRect(x: 0, y: 0, width: b.width, height: half)
        companion.frame = CGRect(x: 0, y: half, width: b.width, height: b.height - half)
        let scale = view.window?.screen.scale ?? UIScreen.main.scale
        gameView.metalLayer.contentsScale = scale
        gameView.metalLayer.drawableSize = CGSize(width: gameView.bounds.width * scale, height: gameView.bounds.height * scale)
        importView?.frame = b
        if b.width > 0 { startIfReady() }
    }

    private func startIfReady() {
        if engineStarted { return }
        if !ImportView.assetsExist {
            if importView == nil {
                let v = ImportView(frame: view.bounds)
                v.onFinished = { [weak self] in
                    self?.importView?.removeFromSuperview(); self?.importView = nil
                    self?.startIfReady()
                }
                view.addSubview(v); importView = v
            }
            return
        }
        engineStarted = true
        startEngine()
    }

    private func startEngine() {
        let docs = String(cString: SDL_AndroidGetExternalStoragePath())
        try? FileManager.default.createDirectory(atPath: docs + "/saves", withIntermediateDirectories: true)
        let ini = docs + "/zelda3.ini"
        if !FileManager.default.fileExists(atPath: ini), let src = Bundle.main.path(forResource: "zelda3", ofType: "ini") {
            try? FileManager.default.copyItem(atPath: src, toPath: ini)
        }
        ios_SetMetalLayer(Unmanaged.passUnretained(gameView.metalLayer).toOpaque())
        setenv("SDL_VIDEODRIVER", "dummy", 1)
        setenv("SDL_JOYSTICK_MFI", "0", 1)  // controllers are read by ControllerMonitor instead
        let t = Thread {
            ios_PrepareSDL()
            var argv: [UnsafeMutablePointer<CChar>?] = [strdup("zelda3"), nil]
            _ = zelda_main(1, &argv)
            NSLog("engine exited")
        }
        t.stackSize = 16 << 20
        t.name = "zelda-engine"
        t.start()
    }
}
