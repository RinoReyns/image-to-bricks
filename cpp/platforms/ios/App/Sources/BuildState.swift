import Foundation
import ImageToBricks

/// The model the next build uses.
struct SelectedModel: Equatable {
    let name: String
    let file: URL
    let rotateXDegrees: Int
}

/// What the build part of the screen shows.
enum BuildPhase: Equatable {
    case idle
    case running
    case done(BuildResult, seconds: Double)
    case failed(String)
}
