import Foundation

/// Files of the repository that the tests read. The tests run in a simulator, which reads the files of the Mac, and
/// are compiled on that Mac, so the path of this source file leads to the repository.
enum RepositoryFiles {
    private static let foldersBetweenThisFileAndTheRepository = 7

    static let root: URL = {
        var folder = URL(fileURLWithPath: #filePath)
        for _ in 0..<foldersBetweenThisFileAndTheRepository {
            folder.deleteLastPathComponent()
        }
        return folder
    }()

    static var publicFixtures: URL { root.appendingPathComponent("tests/fixtures/public") }
    static var goldenFolder: URL { root.appendingPathComponent("cpp/tests/parity_data/golden") }
    static var fontFolder: URL { root.appendingPathComponent("assets/fonts") }
}
