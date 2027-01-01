import Foundation
import ImageToBricks

/// The state of the screen and what its buttons do.
@MainActor
final class BuildViewModel: ObservableObject {
    @Published private(set) var model: SelectedModel?
    @Published var settings = BuildSettings()
    @Published private(set) var phase = BuildPhase.idle

    /// The folder of the bundled font of the pictures (`DejaVuSans.ttf` is in the root of the app bundle).
    private let fontDirectory = Bundle.main.resourceURL ?? Bundle.main.bundleURL

    var canBuild: Bool { model != nil && phase != .running }

    func select(sample: SampleModel) {
        guard let file = sample.bundledFile else {
            phase = .failed(Texts.modelUnreadable)
            return
        }
        model = SelectedModel(name: sample.label, file: file, rotateXDegrees: SampleModel.rotateXDegrees)
        phase = .idle
    }

    func importModel(from result: Result<[URL], Error>) {
        do {
            let picked = try result.get().first
            guard let picked else { return }
            let copy = try ModelFiles.copyIntoApp(picked)
            model = SelectedModel(name: picked.lastPathComponent, file: copy, rotateXDegrees: 0)
            phase = .idle
        } catch {
            phase = .failed("\(Texts.modelUnreadable): \(error.localizedDescription)")
        }
    }

    func build() {
        guard let model, canBuild else { return }
        phase = .running
        let started = Date()
        let options = settings.toOptions(rotateXDegrees: model.rotateXDegrees)
        Task {
            do {
                let result = try await ImageToBricks.build(
                    glbFile: model.file, outDir: ModelFiles.makeOutputFolder(), options: options,
                    fontDirectory: fontDirectory)
                phase = .done(result, seconds: Date().timeIntervalSince(started))
            } catch {
                phase = .failed(error.localizedDescription)
            }
        }
    }

    func backToModelChoice() {
        phase = .idle
    }
}
