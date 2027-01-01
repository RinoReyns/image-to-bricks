import Foundation

/// What a build made.
public struct BuildResult: Equatable {
    /// The piece count of the model, the base included.
    public let pieces: Int
    /// The plate layers of the model.
    public let layers: Int
    /// The files of the output folder, as paths relative to it with "/".
    public let files: [String]
    /// The lines of the run that contain "WARNING".
    public let warnings: [String]
    /// The output folder.
    public let outDir: URL

    static let firstLayerMapPath = "layers/layer_001.png"
    static let instructionsPdfSuffix = "_instructions.pdf"
    static let modelJsonSuffix = "_model.json"

    /// The picture of the lowest layer, or nil when the build wrote no layer maps.
    public var firstLayerMap: URL? { file { $0 == Self.firstLayerMapPath } }

    /// The instruction PDF, or nil when the build was made without the `pdf` option.
    public var instructionsPdf: URL? { file { $0.hasSuffix(Self.instructionsPdfSuffix) } }

    /// The model file (`<name>_model.json`), or nil when the build was made without `save-model-json`.
    public var modelJson: URL? { file { $0.hasSuffix(Self.modelJsonSuffix) } }

    private func file(where matches: (String) -> Bool) -> URL? {
        files.first(where: matches).map { outDir.appendingPathComponent($0) }
    }

    /// Reads the report JSON of the C interface.
    static func fromReportJson(_ reportJson: String, outDir: URL) throws -> BuildResult {
        let report = try JSONDecoder().decode(Report.self, from: Data(reportJson.utf8))
        return BuildResult(
            pieces: report.pieces, layers: report.layers, files: report.files, warnings: report.warnings,
            outDir: outDir)
    }

    private struct Report: Decodable {
        let pieces: Int
        let layers: Int
        let files: [String]
        let warnings: [String]
    }
}
