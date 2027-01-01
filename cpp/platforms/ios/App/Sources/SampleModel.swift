import Foundation

/// A model bundled in the app (copied from tests/fixtures/public of the repository at build time).
enum SampleModel: String, CaseIterable, Identifiable {
    case robot, frog, bear

    /// The bundled samples are modelled lying down: turned 90 degrees round x they stand (the golden builds).
    static let rotateXDegrees = 90

    var id: String { rawValue }
    var label: String { rawValue.capitalized }

    /// The file in the app bundle, or nil when the bundle lacks it.
    var bundledFile: URL? { Bundle.main.url(forResource: rawValue, withExtension: "glb") }
}
