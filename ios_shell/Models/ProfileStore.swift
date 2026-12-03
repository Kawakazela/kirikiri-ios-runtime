import Foundation

final class ProfileStore: ObservableObject {
    @Published private(set) var games: [ShelfGame] = []
    private let encoder: JSONEncoder = {
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        return encoder
    }()
    private let decoder = JSONDecoder()

    init() {
        reload()
    }

    func reload() {
        guard let root = try? profilesRoot() else {
            games = []
            return
        }
        let urls = (try? FileManager.default.contentsOfDirectory(at: root, includingPropertiesForKeys: nil)) ?? []
        games = urls.filter { $0.pathExtension == "json" }.compactMap { url in
            guard let data = try? Data(contentsOf: url),
                  let profile = try? decoder.decode(GameProfile.self, from: data) else {
                return nil
            }
            return ShelfGame(id: url.deletingPathExtension().lastPathComponent, profile: profile)
        }.sorted { $0.id < $1.id }
    }

    func importFolder(_ url: URL) throws -> String {
        let id = uniqueId(preferred: url.lastPathComponent)
        try SaveBookmarkManager.shared.store(url: url, gameId: id, kind: .entry)
        let profile = GameProfile.make(entryLabel: "Games/\(id)", saveLabel: "Saves/\(id)")
        try write(profile, id: id)
        reload()
        return id
    }

    func save(_ profile: GameProfile, id: String) throws {
        try write(profile, id: id)
        reload()
    }

    func setSafeMode(id: String) throws {
        guard var game = games.first(where: { $0.id == id }) else { return }
        game.profile.patches.enabled = false
        try save(game.profile, id: id)
    }

    func delete(id: String) throws {
        let url = try profilesRoot().appendingPathComponent("\(id).json")
        if FileManager.default.fileExists(atPath: url.path) {
            try FileManager.default.removeItem(at: url)
        }
        SaveBookmarkManager.shared.remove(gameId: id)
        reload()
    }

    func writeLaunchCopy(_ profile: GameProfile, id: String) throws -> URL {
        let root = try documents().appendingPathComponent("Runtime", isDirectory: true)
        try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
        let url = root.appendingPathComponent("launch-\(id).json")
        try encoder.encode(profile).write(to: url, options: .atomic)
        return url
    }

    private func write(_ profile: GameProfile, id: String) throws {
        let url = try profilesRoot().appendingPathComponent("\(id).json")
        try encoder.encode(profile).write(to: url, options: .atomic)
    }

    private func uniqueId(preferred: String) -> String {
        let scalars = preferred.unicodeScalars.filter {
            CharacterSet.alphanumerics.contains($0) || $0 == "-" || $0 == "_"
        }
        var base = String(String.UnicodeScalarView(scalars))
        if base.isEmpty { base = "game" }
        if base.count > 48 { base = String(base.prefix(48)) }
        var id = base
        var n = 2
        while games.contains(where: { $0.id == id }) {
            id = "\(base)-\(n)"
            n += 1
        }
        return id
    }

    private func profilesRoot() throws -> URL {
        let root = try documents().appendingPathComponent("Profiles", isDirectory: true)
        try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
        return root
    }

    private func documents() throws -> URL {
        guard let url = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask).first else {
            throw CocoaError(.fileNoSuchFile)
        }
        return url
    }
}
