import SwiftUI

@main
struct KirikiriApp: App {
    @StateObject private var store = ProfileStore()
    @StateObject private var runtime = RuntimeClient()
    @Environment(\.scenePhase) private var scenePhase

    var body: some Scene {
        WindowGroup {
            BookshelfView()
                .environmentObject(store)
                .environmentObject(runtime)
                .onChange(of: scenePhase, perform: { phase in
                    runtime.handleScene(phase)
                })
        }
    }
}
