import ImageToBricks
import XCTest

@testable import ImageToBricksApp

final class BuildSettingsTests: XCTestCase {
    func testTheDefaultsBuildAHollowModelWithAPdf() {
        let options = BuildSettings().toOptions(rotateXDegrees: 90)
        XCTAssertEqual(options["target-studs"], .integer(12))
        XCTAssertEqual(options["rotate-x"], .integer(90))
        XCTAssertEqual(options["hollow"], .flag(true))
        XCTAssertEqual(options["shell"], .integer(2))
        XCTAssertEqual(options["pdf"], .flag(true))
    }

    func testAModelThatIsNotHollowHasNoShell() {
        var settings = BuildSettings()
        settings.hollow = false
        let options = settings.toOptions(rotateXDegrees: 0)
        XCTAssertEqual(options["hollow"], .flag(false))
        XCTAssertNil(options["shell"])
    }

    func testTheStepperRangeContainsTheDefault() {
        XCTAssertTrue(BuildSettings.targetStudsRange.contains(BuildSettings.defaultTargetStuds))
    }
}
