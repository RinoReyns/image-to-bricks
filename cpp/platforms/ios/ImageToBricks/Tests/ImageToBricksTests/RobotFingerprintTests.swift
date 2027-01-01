import XCTest

@testable import ImageToBricks

/// The C++ build in the simulator: the robot built with the options of its golden case must have the canonical
/// fingerprint that Python and the desktop builds write (cpp/tests/parity_data/golden/robot.fingerprint.txt).
final class RobotFingerprintTests: XCTestCase {
    private func buildRobot(extraOptions: [String: OptionValue] = [:]) async throws -> BuildResult {
        let outDir = FileManager.default.temporaryDirectory.appendingPathComponent("robot_\(UUID().uuidString)")
        addTeardownBlock { try? FileManager.default.removeItem(at: outDir) }
        let options = RobotGoldenOptions.forStock(RepositoryFiles.publicFixtures.appendingPathComponent("stock.csv"))
            .merging(extraOptions) { _, extra in extra }
        return try await ImageToBricks.build(
            glbFile: RepositoryFiles.publicFixtures.appendingPathComponent("robot.glb"), outDir: outDir,
            options: options, fontDirectory: RepositoryFiles.fontFolder)
    }

    func testTheRobotHasTheCanonicalFingerprint() async throws {
        let result = try await buildRobot()
        let modelFile = try XCTUnwrap(result.modelJson, "the build wrote no model file")
        let expected = try String(
            contentsOf: RepositoryFiles.goldenFolder.appendingPathComponent("robot.fingerprint.txt"), encoding: .utf8
        ).trimmingCharacters(in: .whitespacesAndNewlines)
        let actual = try ModelFingerprint.ofModelJson(String(contentsOf: modelFile, encoding: .utf8))
        XCTAssertEqual(actual, expected)
    }

    func testTheRobotBuildWritesTheFirstLayerMapAndThePdf() async throws {
        let result = try await buildRobot(extraOptions: ["pdf": true])
        XCTAssertGreaterThan(result.pieces, 0)
        XCTAssertGreaterThan(result.layers, 0)
        XCTAssertTrue(try fileSize(XCTUnwrap(result.firstLayerMap)) > 0)
        XCTAssertTrue(try fileSize(XCTUnwrap(result.instructionsPdf)) > 0)
    }

    func testAMissingModelFileThrowsTheMessageOfTheBuild() async throws {
        let missing = FileManager.default.temporaryDirectory.appendingPathComponent("missing_\(UUID().uuidString).glb")
        let outDir = FileManager.default.temporaryDirectory.appendingPathComponent("none_\(UUID().uuidString)")
        do {
            _ = try await ImageToBricks.build(glbFile: missing, outDir: outDir, fontDirectory: RepositoryFiles.fontFolder)
            XCTFail("the build of a missing file succeeded")
        } catch let error as ImageToBricksError {
            XCTAssertFalse(error.message.isEmpty)
        }
    }

    private func fileSize(_ file: URL) throws -> Int {
        try FileManager.default.attributesOfItem(atPath: file.path)[.size] as? Int ?? 0
    }
}
