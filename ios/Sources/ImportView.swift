import UIKit
import UniformTypeIdentifiers

/// First-run screen: pick your own USA ROM; the game data is built on-device and the ROM is not kept.
final class ImportView: UIView, UIDocumentPickerDelegate {
    var onFinished: (() -> Void)?
    private let titleLabel = UILabel(), bodyLabel = UILabel(), status = UILabel()
    private let button = UIButton(type: .system), spinner = UIActivityIndicatorView(style: .large)

    static var assetsPath: String { String(cString: SDL_AndroidGetExternalStoragePath()) + "/zelda3_assets.dat" }
    static var assetsExist: Bool { FileManager.default.fileExists(atPath: assetsPath) }

    override init(frame: CGRect) {
        super.init(frame: frame)
        backgroundColor = UIColor(red: 0.05, green: 0.05, blue: 0.09, alpha: 1)
        titleLabel.text = "Link to the Past 2D-HD"
        titleLabel.font = .systemFont(ofSize: 34, weight: .heavy); titleLabel.textColor = UIColor(red: 0.95, green: 0.8, blue: 0.3, alpha: 1)
        bodyLabel.text = "Choose your own original, unmodified USA ROM (.sfc or .smc).\nThe game data is prepared once on this device. The ROM itself is not kept, and nothing leaves the device."
        bodyLabel.font = .systemFont(ofSize: 18); bodyLabel.textColor = UIColor(white: 0.8, alpha: 1); bodyLabel.numberOfLines = 0; bodyLabel.textAlignment = .center
        var cfg = UIButton.Configuration.filled(); cfg.title = "Select ROM"; cfg.cornerStyle = .capsule; cfg.baseBackgroundColor = UIColor(red: 0.2, green: 0.55, blue: 0.3, alpha: 1)
        button.configuration = cfg
        button.addTarget(self, action: #selector(pick), for: .touchUpInside)
        status.font = .systemFont(ofSize: 16); status.textColor = UIColor(white: 0.7, alpha: 1); status.numberOfLines = 0; status.textAlignment = .center
        spinner.color = .white
        for v in [titleLabel, bodyLabel, button, status, spinner] as [UIView] { addSubview(v) }
    }
    required init?(coder: NSCoder) { fatalError() }

    override func layoutSubviews() {
        super.layoutSubviews()
        let w = bounds.width, m: CGFloat = 40, cw = w - 2 * m
        var y = bounds.height * 0.22
        titleLabel.frame = CGRect(x: m, y: y, width: cw, height: 44); titleLabel.textAlignment = .center; y += 70
        bodyLabel.frame = CGRect(x: m, y: y, width: cw, height: 110); y += 140
        button.frame = CGRect(x: w / 2 - 110, y: y, width: 220, height: 54); y += 80
        spinner.center = CGPoint(x: w / 2, y: y + 20); y += 60
        status.frame = CGRect(x: m, y: y, width: cw, height: 80)
    }

    @objc private func pick() {
        var types: [UTType] = [.data]
        for e in ["sfc", "smc"] { if let t = UTType(filenameExtension: e) { types.insert(t, at: 0) } }
        let p = UIDocumentPickerViewController(forOpeningContentTypes: types, asCopy: true)
        p.delegate = self
        window?.rootViewController?.present(p, animated: true)
    }

    func documentPicker(_ controller: UIDocumentPickerViewController, didPickDocumentsAt urls: [URL]) {
        guard let url = urls.first, let rom = try? Data(contentsOf: url) else { fail("Could not read that file."); return }
        try? FileManager.default.removeItem(at: url)  // the picker's temporary copy
        run(rom)
    }

    private func fail(_ m: String) { status.text = m; status.textColor = UIColor(red: 1, green: 0.5, blue: 0.5, alpha: 1); button.isEnabled = true; spinner.stopAnimating() }

    private func run(_ rom: Data) {
        status.textColor = UIColor(white: 0.7, alpha: 1)
        status.text = "Preparing game data… this can take a minute."
        button.isEnabled = false; spinner.startAnimating()
        let out = Self.assetsPath, cache = NSTemporaryDirectory(), bundle = Bundle.main.bundlePath
        // CPython must stay on one thread, so use a dedicated one with a big stack.
        let t = Thread { [weak self] in
            var err = [CChar](repeating: 0, count: 512)
            let rc = rom.withUnsafeBytes { raw in
                ios_PythonExtract(bundle, raw.bindMemory(to: UInt8.self).baseAddress, rom.count, cache, out + ".tmp", &err, err.count)
            }
            var msg = String(cString: err)
            if rc == 0 {
                try? FileManager.default.removeItem(atPath: out)
                do { try FileManager.default.moveItem(atPath: out + ".tmp", toPath: out) } catch { msg = "Could not save the game data." ; DispatchQueue.main.async { self?.fail(msg) }; return }
                DispatchQueue.main.async { self?.spinner.stopAnimating(); self?.onFinished?() }
            } else {
                try? FileManager.default.removeItem(atPath: out + ".tmp")
                DispatchQueue.main.async { self?.fail(msg.isEmpty ? "Could not prepare that file." : msg) }
            }
        }
        t.stackSize = 64 << 20
        t.name = "rom-import"
        t.start()
    }
}
