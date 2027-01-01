import XCTest

@testable import ImageToBricks

/// `runBuild` on a fake C interface: what goes in, what comes out, how a failure is reported.
final class ImageToBricksTests: XCTestCase {
    private struct FakeBuilder: NativeBuilder {
        let report: String?
        let error: String
        let recorder: Recorder

        func build(glbPath: String, optionsJson: String, outDir: String) -> String? {
            recorder.calls.append((glbPath, optionsJson, outDir))
            return report
        }

        func lastError() -> String { error }
    }

    private final class Recorder {
        var calls: [(glbPath: String, optionsJson: String, outDir: String)] = []
    }

    private let report = #"{"pieces":7,"layers":3,"files":["layers/layer_001.png","robot_instructions.pdf"],"warnings":["WARNING x"]}"#
    private let glbFile = URL(fileURLWithPath: "/models/robot.glb")
    private let outDir = URL(fileURLWithPath: "/out")
    private let fontDirectory = URL(fileURLWithPath: "/fonts")

    private func run(_ builder: FakeBuilder, options: [String: OptionValue] = [:]) throws -> BuildResult {
        try ImageToBricks.runBuild(
            native: builder, glbFile: glbFile, outDir: outDir, options: options, fontDirectory: fontDirectory)
    }

    func testTheReportBecomesABuildResultWithItsFiles() throws {
        let result = try run(FakeBuilder(report: report, error: "", recorder: Recorder()))
        XCTAssertEqual(result.pieces, 7)
        XCTAssertEqual(result.layers, 3)
        XCTAssertEqual(result.warnings, ["WARNING x"])
        XCTAssertEqual(result.firstLayerMap?.path, "/out/layers/layer_001.png")
        XCTAssertEqual(result.instructionsPdf?.path, "/out/robot_instructions.pdf")
        XCTAssertNil(result.modelJson)
    }

    func testThePathsAndTheOptionsWithTheFontFolderReachTheCInterface() throws {
        let recorder = Recorder()
        _ = try run(FakeBuilder(report: report, error: "", recorder: recorder), options: ["target-studs": 12])
        let call = try XCTUnwrap(recorder.calls.first)
        XCTAssertEqual(call.glbPath, "/models/robot.glb")
        XCTAssertEqual(call.outDir, "/out")
        XCTAssertEqual(call.optionsJson, #"{"font-dir":"/fonts","target-studs":12}"#)
    }

    func testAnOptionOfTheCallerWinsOverTheFontFolder() throws {
        let recorder = Recorder()
        _ = try run(FakeBuilder(report: report, error: "", recorder: recorder), options: ["font-dir": "/mine"])
        XCTAssertEqual(recorder.calls.first?.optionsJson, #"{"font-dir":"/mine"}"#)
    }

    func testAFailedBuildThrowsTheMessageOfTheCInterface() {
        let builder = FakeBuilder(report: nil, error: "cannot read model", recorder: Recorder())
        XCTAssertThrowsError(try run(builder)) { error in
            XCTAssertEqual(error as? ImageToBricksError, ImageToBricksError("cannot read model"))
        }
    }
}
