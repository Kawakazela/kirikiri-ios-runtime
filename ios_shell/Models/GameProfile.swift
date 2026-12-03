import Foundation

struct GameProfile: Codable, Equatable {
    struct Display: Codable, Equatable {
        var orientation: String
        var contentScale: Double
        var fullscreen: Bool
        var scaleMode: String

        enum CodingKeys: String, CodingKey {
            case orientation
            case contentScale = "content_scale"
            case fullscreen
            case scaleMode = "scale_mode"
        }
    }

    struct PatchFile: Codable, Equatable, Identifiable {
        var name: String
        var enabled: Bool
        var id: String { name }
    }

    struct Patches: Codable, Equatable {
        var enabled: Bool
        var order: [PatchFile]
    }

    struct Fonts: Codable, Equatable {
        var fallback: [String]
        var encodingHint: String

        enum CodingKeys: String, CodingKey {
            case fallback
            case encodingHint = "encoding_hint"
        }
    }

    struct Plugins: Codable, Equatable {
        var strategy: String
        var policy: [String: String]
    }

    struct TouchBinding: Codable, Equatable {
        var gesture: String
        var target: String
    }

    var engineMode: String
    var entryDir: String
    var saveDir: String
    var display: Display
    var patches: Patches
    var fonts: Fonts
    var plugins: Plugins
    var touchMapping: [TouchBinding]

    enum CodingKeys: String, CodingKey {
        case engineMode = "engine_mode"
        case entryDir = "entry_dir"
        case saveDir = "save_dir"
        case display, patches, fonts, plugins
        case touchMapping = "touch_mapping"
    }

    static func make(entryLabel: String, saveLabel: String) -> GameProfile {
        GameProfile(
            engineMode: "krkrsdl2",
            entryDir: entryLabel,
            saveDir: saveLabel,
            display: Display(orientation: "landscape", contentScale: 1, fullscreen: true, scaleMode: "aspect_fit"),
            patches: Patches(enabled: false, order: [
                PatchFile(name: "patch.xp3", enabled: true),
                PatchFile(name: "patch.tjs", enabled: true),
                PatchFile(name: "xp3filter.tjs", enabled: false)
            ]),
            fonts: Fonts(fallback: ["Ume Gothic"], encodingHint: "auto"),
            plugins: Plugins(strategy: "native_then_stub", policy: [:]),
            touchMapping: []
        )
    }
}

struct ShelfGame: Identifiable, Equatable {
    var id: String
    var profile: GameProfile
}
