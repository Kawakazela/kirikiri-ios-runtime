import SwiftUI

struct ConfigEditorView: View {
    @EnvironmentObject private var store: ProfileStore
    let gameId: String
    @State private var profile = GameProfile.make(entryLabel: "Games/game", saveLabel: "Saves/game")
    @State private var pickingSave = false
    @State private var errorText = ""

    var body: some View {
        Form {
            if !errorText.isEmpty {
                Text(errorText).foregroundColor(.red)
            }
            Section(header: Text("补丁")) {
                Toggle("启用同层补丁", isOn: $profile.patches.enabled)
                Text("关闭就是无补丁安全模式。已列出的文件也不会加载。")
                    .font(.footnote)
                    .foregroundColor(.secondary)
                ForEach(profile.patches.order.indices, id: \.self) { index in
                    Toggle(profile.patches.order[index].name, isOn: $profile.patches.order[index].enabled)
                    HStack {
                        Button("上移") { move(index, by: -1) }
                            .disabled(index == 0)
                        Button("下移") { move(index, by: 1) }
                            .disabled(index == profile.patches.order.count - 1)
                    }
                }
            }
            Section(header: Text("编码与缩放")) {
                Picker("编码", selection: $profile.fonts.encodingHint) {
                    Text("自动").tag("auto")
                    Text("UTF-8").tag("utf8")
                    Text("GB18030").tag("gb18030")
                    Text("Shift_JIS").tag("shift_jis")
                }
                Picker("缩放", selection: $profile.display.scaleMode) {
                    Text("适应").tag("aspect_fit")
                    Text("填充").tag("aspect_fill")
                    Text("整数").tag("integer")
                }
            }
            Section(header: Text("插件")) {
                Picker("策略", selection: $profile.plugins.strategy) {
                    Text("原生然后 stub").tag("native_then_stub")
                    Text("严格").tag("strict")
                }
            }
            Section(header: Text("存档目录")) {
                Text(SaveBookmarkManager.shared.hasBookmark(gameId: gameId, kind: .save) ? "已绑定外部目录" : "未绑定")
                Button("选择存档目录") { pickingSave = true }
                Text("启动前会把 bookmark 解析出的路径写入启动副本的 save_dir。书架里的 JSON 仍只记相对标签。")
                    .font(.footnote)
                    .foregroundColor(.secondary)
            }
        }
        .navigationTitle(gameId)
        .onAppear(perform: load)
        .onDisappear(perform: persist)
        .sheet(isPresented: $pickingSave) {
            FolderPicker { url in
                pickingSave = false
                do {
                    try SaveBookmarkManager.shared.store(url: url, gameId: gameId, kind: .save)
                    errorText = ""
                } catch {
                    errorText = error.localizedDescription
                }
            }
        }
    }

    private func load() {
        if let game = store.games.first(where: { $0.id == gameId }) {
            profile = game.profile
        }
    }

    private func persist() {
        do {
            try store.save(profile, id: gameId)
        } catch {
            errorText = error.localizedDescription
        }
    }

    private func move(_ index: Int, by offset: Int) {
        let next = index + offset
        guard profile.patches.order.indices.contains(next) else { return }
        profile.patches.order.swapAt(index, next)
    }
}
