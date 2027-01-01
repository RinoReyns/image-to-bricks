/// Every text of the screen, in one place.
enum Texts {
    static let appName = "Image to Bricks"
    static let loadModel = "Load model (.glb)…"
    static let selected = "Selected"
    static let noModelSelected = "No model selected"
    static let samples = "Samples, ready to use"
    static let options = "Options"
    static let targetStuds = "Target studs"
    static let hollow = "Hollow (shell 2)"
    static let instructionPdf = "Instruction PDF"
    static let build = "Build"
    static let building = "Building…"
    static let optionsLocked = "The options are locked while it builds"
    static let openPdf = "Open PDF"
    static let backToModelChoice = "Back to model choice"
    static let pieces = "Pieces"
    static let layers = "Layers"
    static let firstLayerMap = "First layer map"
    static let noPdfWritten = "This build wrote no PDF (the option is off)"
    static let buildFailed = "The build failed"
    static let modelUnreadable = "The model file could not be read"

    static func summary(warnings: Int, files: Int, seconds: Double) -> String {
        "\(warnings) warnings · \(files) files · \(String(format: "%.1f", seconds)) s"
    }
}
