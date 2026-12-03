import GameController
import KrkrRuntime
import SwiftUI
import UIKit

struct EngineHostView: UIViewControllerRepresentable {
    let runtime: RuntimeClient
    let stepping: Bool

    func makeUIViewController(context: Context) -> EngineHostController {
        let controller = EngineHostController()
        controller.runtime = runtime
        return controller
    }

    func updateUIViewController(_ controller: EngineHostController, context: Context) {
        controller.runtime = runtime
        controller.sync(stepping: stepping)
    }
}

final class EngineHostController: UIViewController {
    var runtime: RuntimeClient?
    private var link: CADisplayLink?
    private var attached = false
    private var lastX = 0
    private var lastY = 0

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = .black
        let label = UILabel()
        label.text = "引擎宿主"
        label.textColor = .white
        label.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(label)
        NSLayoutConstraint.activate([
            label.centerXAnchor.constraint(equalTo: view.centerXAnchor),
            label.centerYAnchor.constraint(equalTo: view.centerYAnchor)
        ])
        // Double-tap is UIPencilInteraction from iOS 12.1. Only squeeze needs 17.5.
        let pencil = UIPencilInteraction()
        pencil.delegate = self
        view.addInteraction(pencil)
        watchControllers()
        let display = CADisplayLink(target: self, selector: #selector(tick))
        display.isPaused = true
        display.add(to: .main, forMode: .common)
        link = display
    }

    deinit {
        link?.invalidate()
    }

    func sync(stepping: Bool) {
        link?.isPaused = !stepping
        guard stepping, !attached else { return }
        if krkr_attach_host_view(Unmanaged.passUnretained(view).toOpaque()) == 0 {
            attached = true
        }
    }

    override func viewDidAppear(_ animated: Bool) {
        super.viewDidAppear(animated)
        becomeFirstResponder()
    }

    override var canBecomeFirstResponder: Bool { true }

    override var keyCommands: [UIKeyCommand]? {
        let commands = [
            command(" ", [], #selector(advance)),
            command("\r", [], #selector(advance)),
            command(" ", .control, #selector(fastForward)),
            command("f", .control, #selector(fastForward)),
            command(UIKeyCommand.inputEscape, [], #selector(menu)),
            command("a", [], #selector(autoMode)),
            command("h", [], #selector(backlog)),
            command("x", [], #selector(cancel)),
            command(UIKeyCommand.inputUpArrow, [], #selector(up)),
            command(UIKeyCommand.inputDownArrow, [], #selector(down)),
            command(UIKeyCommand.inputLeftArrow, [], #selector(left)),
            command(UIKeyCommand.inputRightArrow, [], #selector(right))
        ]
        commands.forEach { $0.wantsPriorityOverSystemBehavior = true }
        return commands
    }

    @objc private func tick() {
        runtime?.step(delta: link?.duration ?? 0)
    }

    @objc private func advance() { runtime?.send(.advance) }
    @objc private func menu() { runtime?.send(.menu) }
    @objc private func fastForward() { runtime?.send(.fastForwardToggle) }
    @objc private func autoMode() { runtime?.send(.autoMode) }
    @objc private func backlog() { runtime?.send(.backlog) }
    @objc private func cancel() { runtime?.send(.cancel) }
    @objc private func up() { runtime?.send(.up) }
    @objc private func down() { runtime?.send(.down) }
    @objc private func left() { runtime?.send(.left) }
    @objc private func right() { runtime?.send(.right) }

    private func command(_ input: String, _ flags: UIKeyModifierFlags, _ action: Selector) -> UIKeyCommand {
        UIKeyCommand(input: input, modifierFlags: flags, action: action)
    }

    private func watchControllers() {
        NotificationCenter.default.addObserver(self, selector: #selector(controllerConnected), name: .GCControllerDidConnect, object: nil)
        GCController.controllers().forEach(bind)
    }

    @objc private func controllerConnected(_ note: Notification) {
        if let controller = note.object as? GCController {
            bind(controller)
        }
    }

    private func bind(_ controller: GCController) {
        guard let pad = controller.extendedGamepad else { return }
        pad.buttonA.pressedChangedHandler = { [weak self] _, _, pressed in
            if pressed { self?.advance() }
        }
        pad.buttonB.pressedChangedHandler = { [weak self] _, _, pressed in
            if pressed { self?.cancel() }
        }
        pad.buttonX.pressedChangedHandler = { [weak self] _, _, pressed in
            if pressed { self?.menu() }
        }
        pad.buttonY.pressedChangedHandler = { [weak self] _, _, pressed in
            if pressed { self?.backlog() }
        }
        pad.leftShoulder.pressedChangedHandler = { [weak self] _, _, pressed in
            if pressed { self?.fastForward() }
        }
        pad.rightShoulder.pressedChangedHandler = { [weak self] _, _, pressed in
            if pressed { self?.autoMode() }
        }
        pad.dpad.valueChangedHandler = { [weak self] _, x, y in
            self?.sendDirection(x: x, y: y)
        }
    }

    private func sendDirection(x: Float, y: Float) {
        let nextX = x > 0.5 ? 1 : x < -0.5 ? -1 : 0
        let nextY = y > 0.5 ? 1 : y < -0.5 ? -1 : 0
        if nextY == 1 && lastY != 1 { up() }
        if nextY == -1 && lastY != -1 { down() }
        if nextX == -1 && lastX != -1 { left() }
        if nextX == 1 && lastX != 1 { right() }
        lastX = nextX
        lastY = nextY
    }
}

extension EngineHostController: UIPencilInteractionDelegate {
    func pencilInteractionDidTap(_ interaction: UIPencilInteraction) {
        runtime?.send(.menu)
    }

    @available(iOS 17.5, *)
    func pencilInteraction(_ interaction: UIPencilInteraction, didReceiveTap tap: UIPencilInteraction.Tap) {
        runtime?.send(.menu)
    }

    @available(iOS 17.5, *)
    func pencilInteraction(_ interaction: UIPencilInteraction, didReceiveSqueeze squeeze: UIPencilInteraction.Squeeze) {
        runtime?.send(.menu)
    }
}
