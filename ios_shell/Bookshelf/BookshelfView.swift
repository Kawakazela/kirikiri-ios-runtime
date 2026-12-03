import SwiftUI

struct BookshelfView: View {
    @EnvironmentObject private var store: ProfileStore
    @State private var importing = false
    @State private var pendingDelete: ShelfGame?
    @State private var errorText = ""

    var body: some View {
        NavigationView {
            List {
                if !errorText.isEmpty {
                    Text(errorText).foregroundColor(.red)
                }
                ForEach(store.games) { game in
                    VStack(alignment: .leading, spacing: 8) {
                        Text(game.id).font(.headline)
                        Text(game.profile.entryDir).font(.subheadline).foregroundColor(.secondary)
                        Text(game.profile.patches.enabled ? "补丁开" : "无补丁安全模式")
                            .font(.caption)
                            .padding(.horizontal, 8)
                            .padding(.vertical, 4)
                            .background(Color.secondary.opacity(0.15))
                            .cornerRadius(6)
                        HStack {
                            Button("无补丁安全模式") {
                                do {
                                    try store.setSafeMode(id: game.id)
                                } catch {
                                    errorText = error.localizedDescription
                                }
                            }
                            NavigationLink("配置", destination: ConfigEditorView(gameId: game.id))
                            NavigationLink("进入", destination: PlayerContainerView(gameId: game.id))
                        }
                        .font(.callout)
                    }
                    .padding(.vertical, 4)
                    .swipeActions {
                        Button(role: .destructive) {
                            pendingDelete = game
                        } label: {
                            Text("删除")
                        }
                    }
                }
            }
            .navigationTitle("书架")
            .toolbar {
                Button("导入") { importing = true }
            }
        }
        .navigationViewStyle(StackNavigationViewStyle())
        .sheet(isPresented: $importing) {
            FolderPicker { url in
                importing = false
                do {
                    _ = try store.importFolder(url)
                    errorText = ""
                } catch {
                    errorText = error.localizedDescription
                }
            }
        }
        .confirmationDialog("只移出书架，不删除游戏文件夹。", isPresented: Binding(
            get: { pendingDelete != nil },
            set: { if !$0 { pendingDelete = nil } }
        ), titleVisibility: .visible) {
            Button("移出书架", role: .destructive) {
                guard let game = pendingDelete else { return }
                do {
                    try store.delete(id: game.id)
                } catch {
                    errorText = error.localizedDescription
                }
                pendingDelete = nil
            }
            Button("取消", role: .cancel) { pendingDelete = nil }
        }
    }
}
