import SwiftUI

/// The one screen of the test app: choose a model and options, wait for the build, read the result.
struct MainView: View {
    @StateObject private var viewModel = BuildViewModel()

    var body: some View {
        NavigationStack {
            content
                .navigationTitle(Texts.appName)
                .navigationBarTitleDisplayMode(.inline)
        }
    }

    @ViewBuilder
    private var content: some View {
        switch viewModel.phase {
        case .running:
            RunningView(modelName: viewModel.model?.name)
        case .done(let result, let seconds):
            ResultView(result: result, seconds: seconds, onBack: viewModel.backToModelChoice)
        case .idle, .failed:
            StartView(viewModel: viewModel)
        }
    }
}
