import SwiftUI
import ImageToBricks

/// Step 3: the piece and layer counts, the map of the first layer and the PDF.
struct ResultView: View {
    let result: BuildResult
    let seconds: Double
    let onBack: () -> Void

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                CountRow(label: Texts.pieces, value: result.pieces)
                CountRow(label: Texts.layers, value: result.layers)
                firstLayerMap
                Text(Texts.summary(warnings: result.warnings.count, files: result.files.count, seconds: seconds))
                    .font(.footnote).foregroundColor(.secondary)
                pdfButton
                Button(Texts.backToModelChoice, action: onBack)
                    .buttonStyle(.bordered)
                    .frame(maxWidth: .infinity)
            }
            .padding()
        }
    }

    @ViewBuilder
    private var firstLayerMap: some View {
        if let mapFile = result.firstLayerMap, let picture = UIImage(contentsOfFile: mapFile.path) {
            Text(Texts.firstLayerMap)
            Image(uiImage: picture)
                .resizable()
                .interpolation(.none)
                .scaledToFit()
                .frame(maxWidth: .infinity)
        }
    }

    @ViewBuilder
    private var pdfButton: some View {
        if let pdf = result.instructionsPdf {
            ShareLink(item: pdf) {
                Text(Texts.openPdf).frame(maxWidth: .infinity)
            }
            .buttonStyle(.borderedProminent)
        } else {
            Text(Texts.noPdfWritten).font(.footnote).foregroundColor(.secondary)
        }
    }
}

private struct CountRow: View {
    let label: String
    let value: Int

    var body: some View {
        HStack {
            Text(label)
            Spacer()
            Text("\(value)").font(.system(size: 28, weight: .semibold))
        }
    }
}
