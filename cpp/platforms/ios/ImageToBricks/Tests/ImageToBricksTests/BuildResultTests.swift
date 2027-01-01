import XCTest

@testable import ImageToBricks

final class BuildResultTests: XCTestCase {
    func testAModelFileIsFoundBySuffix() throws {
        let report = #"{"pieces":1,"layers":1,"files":["robot_model.json"],"warnings":[]}"#
        let result = try BuildResult.fromReportJson(report, outDir: URL(fileURLWithPath: "/out"))
        XCTAssertEqual(result.modelJson?.path, "/out/robot_model.json")
        XCTAssertNil(result.firstLayerMap)
    }

    func testAReportWithoutPiecesIsRefused() {
        XCTAssertThrowsError(try BuildResult.fromReportJson("{}", outDir: URL(fileURLWithPath: "/out")))
    }
}
