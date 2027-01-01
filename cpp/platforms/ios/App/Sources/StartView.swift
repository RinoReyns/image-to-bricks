import SwiftUI
import UniformTypeIdentifiers

/// Step 1: the model, the options and the Build button (and the message of a failed build).
struct StartView: View {
    @ObservedObject var viewModel: BuildViewModel
    @State private var isPickingFile = false

    private static let glbType = UTType(filenameExtension: "glb") ?? .data

    var body: some View {
        Form {
            modelSection
            optionsSection
            if case .failed(let message) = viewModel.phase {
                Section(Texts.buildFailed) {
                    Text(message).foregroundColor(.red)
                }
            }
            Section {
                Button(Texts.build, action: viewModel.build)
                    .frame(maxWidth: .infinity)
                    .disabled(!viewModel.canBuild)
            }
        }
        .fileImporter(
            isPresented: $isPickingFile, allowedContentTypes: [Self.glbType], allowsMultipleSelection: false,
            onCompletion: viewModel.importModel(from:))
    }

    private var modelSection: some View {
        Section {
            LabeledContent(Texts.selected, value: viewModel.model?.name ?? Texts.noModelSelected)
            Button(Texts.loadModel) { isPickingFile = true }
            Picker(Texts.samples, selection: sampleBinding) {
                Text("–").tag(SampleModel?.none)
                ForEach(SampleModel.allCases) { sample in
                    Text(sample.label).tag(SampleModel?.some(sample))
                }
            }
            .pickerStyle(.segmented)
        }
    }

    private var optionsSection: some View {
        Section(Texts.options) {
            Stepper(value: $viewModel.settings.targetStuds, in: BuildSettings.targetStudsRange) {
                Text("\(Texts.targetStuds): \(viewModel.settings.targetStuds)")
            }
            Toggle(Texts.hollow, isOn: $viewModel.settings.hollow)
            Toggle(Texts.instructionPdf, isOn: $viewModel.settings.makePdf)
        }
    }

    /// The picker shows the chosen sample; a model from the file picker shows none.
    private var sampleBinding: Binding<SampleModel?> {
        Binding(
            get: { SampleModel.allCases.first { $0.label == viewModel.model?.name } },
            set: { sample in
                if let sample { viewModel.select(sample: sample) }
            })
    }
}
