import Foundation

/// Brings a model the user picked into the app's own folder; a picked file may be read only while its security scope is open.
enum ModelFiles {
    private static let importFolderName = "imported_models"

    /// - Parameter picked: the file the picker returned.
    /// - Returns: a copy of it in the temporary folder of the app.
    static func copyIntoApp(_ picked: URL) throws -> URL {
        let isScoped = picked.startAccessingSecurityScopedResource()
        defer {
            if isScoped { picked.stopAccessingSecurityScopedResource() }
        }
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(importFolderName)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let target = folder.appendingPathComponent(picked.lastPathComponent)
        try? FileManager.default.removeItem(at: target)
        try FileManager.default.copyItem(at: picked, to: target)
        return target
    }

    /// A new, empty output folder for one build.
    static func makeOutputFolder() -> URL {
        FileManager.default.temporaryDirectory.appendingPathComponent("build_\(UUID().uuidString)")
    }
}
