import Foundation

final class SaveBookmarkManager {
    static let shared = SaveBookmarkManager()

    enum Kind: String {
        case entry
        case save
    }

    private var accessed: [URL] = []

    func store(url: URL, gameId: String, kind: Kind) throws {
        let accessing = url.startAccessingSecurityScopedResource()
        defer {
            if accessing { url.stopAccessingSecurityScopedResource() }
        }
        let data = try url.bookmarkData(options: [], includingResourceValuesForKeys: nil, relativeTo: nil)
        try data.write(to: try file(id: gameId, kind: kind), options: .atomic)
    }

    func resolve(gameId: String, kind: Kind) throws -> URL {
        let data = try Data(contentsOf: try file(id: gameId, kind: kind))
        var stale = false
        let url = try URL(resolvingBookmarkData: data, options: [], relativeTo: nil, bookmarkDataIsStale: &stale)
        if url.startAccessingSecurityScopedResource() {
            accessed.append(url)
        }
        if stale {
            try store(url: url, gameId: gameId, kind: kind)
        }
        return url
    }

    func hasBookmark(gameId: String, kind: Kind) -> Bool {
        guard let url = try? file(id: gameId, kind: kind) else { return false }
        return FileManager.default.fileExists(atPath: url.path)
    }

    func stopAll() {
        for url in accessed {
            url.stopAccessingSecurityScopedResource()
        }
        accessed.removeAll()
    }

    func remove(gameId: String) {
        for kind in [Kind.entry, Kind.save] {
            if let url = try? file(id: gameId, kind: kind) {
                try? FileManager.default.removeItem(at: url)
            }
        }
    }

    private func file(id: String, kind: Kind) throws -> URL {
        let root = try documents().appendingPathComponent("Bookmarks", isDirectory: true)
        try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
        return root.appendingPathComponent("\(id).\(kind.rawValue).bookmark")
    }

    private func documents() throws -> URL {
        guard let url = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask).first else {
            throw CocoaError(.fileNoSuchFile)
        }
        return url
    }
}
