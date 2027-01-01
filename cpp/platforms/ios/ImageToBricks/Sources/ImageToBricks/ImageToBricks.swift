import Foundation

/// The C++ build of image-to-bricks: a GLB model in; a brick model, CSV files, layer pictures and a PDF out.
public enum ImageToBricks {
    private static let fontDirOption = "font-dir"
    private static let buildThreadName = "itb-build"

    // The C++ build recurses over the model, and a secondary thread has a small stack (512 KB): the build runs on a
    // thread of its own with room.
    private static let buildThreadStackBytes = 64 * 1024 * 1024

    // One build runs at a time in a process (the C interface keeps its results per thread, and a model takes memory);
    // the others wait here.
    private static let oneBuildAtATime = NSLock()

    /// Builds a model and writes its files; takes seconds to minutes, on a thread of its own.
    ///
    /// - Parameters:
    ///   - glbFile: the model file.
    ///   - outDir: the output folder; made when missing.
    ///   - options: the options of the command line `itb` by name, as `OptionValue`s.
    ///   - fontDirectory: the folder that holds `DejaVuSans.ttf`, the font of the pictures (the `font-dir` option).
    /// - Returns: what the build made.
    /// - Throws: `ImageToBricksError` when the build fails, with the command line's own message.
    public static func build(
        glbFile: URL,
        outDir: URL,
        options: [String: OptionValue] = [:],
        fontDirectory: URL
    ) async throws -> BuildResult {
        try await withCheckedThrowingContinuation { continuation in
            let thread = Thread {
                continuation.resume(
                    with: Result {
                        try runBuildOneAtATime(
                            native: CApiBuilder(), glbFile: glbFile, outDir: outDir, options: options,
                            fontDirectory: fontDirectory)
                    })
            }
            thread.name = buildThreadName
            thread.stackSize = buildThreadStackBytes
            thread.start()
        }
    }

    private static func runBuildOneAtATime(
        native: NativeBuilder, glbFile: URL, outDir: URL, options: [String: OptionValue], fontDirectory: URL
    ) throws -> BuildResult {
        oneBuildAtATime.lock()
        defer { oneBuildAtATime.unlock() }
        return try runBuild(
            native: native, glbFile: glbFile, outDir: outDir, options: options, fontDirectory: fontDirectory)
    }

    /// The build itself, on any `NativeBuilder`; both native calls run on the calling thread.
    static func runBuild(
        native: NativeBuilder, glbFile: URL, outDir: URL, options: [String: OptionValue], fontDirectory: URL
    ) throws -> BuildResult {
        let allOptions = [fontDirOption: OptionValue.text(fontDirectory.path)].merging(options) { _, yours in yours }
        let optionsJson = try optionsToJson(allOptions)
        guard let report = native.build(glbPath: glbFile.path, optionsJson: optionsJson, outDir: outDir.path) else {
            throw ImageToBricksError(native.lastError())
        }
        return try BuildResult.fromReportJson(report, outDir: outDir)
    }
}
