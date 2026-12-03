import SwiftUI

struct PlayerContainerView: View {
    @EnvironmentObject private var store: ProfileStore
    @EnvironmentObject private var runtime: RuntimeClient
    let gameId: String
    @State private var toolbarVisible = true
    @State private var showLog = false
    @State private var errorText = ""

    var body: some View {
        GeometryReader { geo in
            ZStack(alignment: .bottom) {
                EngineHostView(runtime: runtime, stepping: runtime.stepping)
                if toolbarVisible {
                    toolbar
                } else {
                    HStack {
                        Spacer()
                        Button("工具") { toolbarVisible = true }
                            .padding(8)
                            .background(Color.black.opacity(0.45))
                            .foregroundColor(.white)
                    }
                }
            }
            .onAppear {
                runtime.resize(width: Int(geo.size.width), height: Int(geo.size.height), scale: Float(UIScreen.main.scale))
                launch()
            }
            .onChange(of: geo.size, perform: { size in
                runtime.resize(width: Int(size.width), height: Int(size.height), scale: Float(UIScreen.main.scale))
            })
        }
        .navigationTitle(gameId)
        .navigationBarTitleDisplayMode(.inline)
        .sheet(isPresented: $showLog) {
            NavigationView {
                List(Array(runtime.lines.enumerated()), id: \.offset) { item in
                    Text(item.element).font(.caption)
                }
                .navigationTitle("日志")
                .toolbar {
                    Button("关闭") { showLog = false }
                }
            }
        }
        .onDisappear {
            runtime.stop()
            SaveBookmarkManager.shared.stopAll()
        }
    }

    private var toolbar: some View {
        VStack(spacing: 8) {
            if !errorText.isEmpty {
                Text(errorText).font(.footnote).foregroundColor(.white)
            }
            HStack {
                Button("推进") { runtime.send(.advance) }
                Button("菜单") { runtime.send(.menu) }
                Button("快进") { runtime.send(.fastForwardToggle) }
                Button("自动") { runtime.send(.autoMode) }
                Button("历史") { runtime.send(.backlog) }
                Button("日志") { showLog = true }
                Button("收起") { toolbarVisible = false }
            }
            .font(.callout)
        }
        .padding(10)
        .frame(maxWidth: .infinity)
        .background(Color.black.opacity(0.45))
        .foregroundColor(.white)
    }

    private func launch() {
        guard let game = store.games.first(where: { $0.id == gameId }) else {
            errorText = "找不到这个游戏的配置。"
            return
        }
        let bookmarks = SaveBookmarkManager.shared
        guard bookmarks.hasBookmark(gameId: gameId, kind: .entry) else {
            errorText = "没有游戏目录 bookmark。"
            return
        }
        guard bookmarks.hasBookmark(gameId: gameId, kind: .save) else {
            errorText = "先在配置里选择存档目录。"
            return
        }
        do {
            let entry = try bookmarks.resolve(gameId: gameId, kind: .entry)
            let save = try bookmarks.resolve(gameId: gameId, kind: .save)
            var launch = game.profile
            launch.entryDir = entry.path
            launch.saveDir = save.path
            let url = try store.writeLaunchCopy(launch, id: gameId)
            guard runtime.open(profilePath: url.path), runtime.start() else {
                errorText = "引擎没有接受这份配置。"
                return
            }
            errorText = ""
        } catch {
            errorText = error.localizedDescription
        }
    }
}
