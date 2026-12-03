import KrkrRuntime
import SwiftUI

final class RuntimeClient: ObservableObject {
    enum Action {
        case advance, menu, fastForwardToggle, autoMode, backlog, cancel, up, down, left, right
    }

    @Published private(set) var lines: [String] = []
    @Published private(set) var stepping = false
    private var wantsFrames = false
    private var pausedByScene = false
    private var started = false

    private static let thunk: KrkrLogCallback = { message, userdata in
        guard let message, let userdata else { return }
        let client = Unmanaged<RuntimeClient>.fromOpaque(userdata).takeUnretainedValue()
        client.appendLog(String(cString: message))
    }

    init() {
        krkr_set_log_callback(RuntimeClient.thunk, Unmanaged.passUnretained(self).toOpaque())
    }

    deinit {
        krkr_set_log_callback(nil, nil)
        krkr_stop()
    }

    func open(profilePath: String) -> Bool {
        lines.removeAll()
        started = false
        wantsFrames = false
        stepping = false
        return krkr_init_with_profile(profilePath) == 0
    }

    func start() -> Bool {
        guard krkr_start() == 0 else { return false }
        started = true
        wantsFrames = true
        stepping = true
        return true
    }

    func step(delta: Double) {
        guard wantsFrames else { return }
        _ = krkr_step_frame(delta)
    }

    func pause() {
        guard started, wantsFrames else { return }
        _ = krkr_pause()
        wantsFrames = false
        stepping = false
    }

    func resume() {
        guard started, !wantsFrames else { return }
        _ = krkr_resume()
        wantsFrames = true
        stepping = true
    }

    func stop() {
        guard started else { return }
        _ = krkr_stop()
        started = false
        wantsFrames = false
        stepping = false
        pausedByScene = false
    }

    func resize(width: Int, height: Int, scale: Float) {
        _ = krkr_resize_viewport(Int32(width), Int32(height), scale)
    }

    func send(_ action: Action) {
        _ = krkr_send_action(cAction(action))
    }

    func handleScene(_ phase: ScenePhase) {
        if phase == .active {
            guard pausedByScene else { return }
            resume()
            pausedByScene = false
            return
        }
        guard started, wantsFrames else { return }
        pause()
        pausedByScene = true
    }

    private func appendLog(_ line: String) {
        let update = {
            self.lines.append(line)
            if self.lines.count > 200 {
                self.lines.removeFirst(self.lines.count - 200)
            }
        }
        if Thread.isMainThread {
            update()
        } else {
            DispatchQueue.main.async(execute: update)
        }
    }

    private func cAction(_ action: Action) -> KrkrInputAction {
        switch action {
        case .advance: return KRKR_ACTION_ADVANCE
        case .menu: return KRKR_ACTION_MENU
        case .fastForwardToggle: return KRKR_ACTION_FAST_FORWARD_TOGGLE
        case .autoMode: return KRKR_ACTION_AUTO_MODE
        case .backlog: return KRKR_ACTION_BACKLOG
        case .cancel: return KRKR_ACTION_CANCEL
        case .up: return KRKR_ACTION_UP
        case .down: return KRKR_ACTION_DOWN
        case .left: return KRKR_ACTION_LEFT
        case .right: return KRKR_ACTION_RIGHT
        }
    }
}
