import SwiftUI

/// Step 2: a build is running.
struct RunningView: View {
    let modelName: String?

    var body: some View {
        VStack(spacing: 16) {
            Text("\(Texts.selected): \(modelName ?? Texts.noModelSelected)")
            ProgressView()
            Text(Texts.building).font(.headline)
            Text(Texts.optionsLocked).font(.footnote).foregroundColor(.secondary)
        }
        .padding()
    }
}
