import XCTest

@testable import ImageToBricks

final class OptionsJsonTests: XCTestCase {
    func testNumbersTextsAndFlagsAreWrittenWithSortedKeys() throws {
        let json = try optionsToJson(["target-studs": 12, "hollow": true, "base-shape": "rounded", "threshold": 0.05])
        XCTAssertEqual(json, #"{"base-shape":"rounded","hollow":true,"target-studs":12,"threshold":0.05}"#)
    }

    func testAFalseFlagIsWrittenAsFalseForTheCInterfaceToLeaveOut() throws {
        XCTAssertEqual(try optionsToJson(["pdf": false]), #"{"pdf":false}"#)
    }

    func testAListBecomesAnArray() throws {
        XCTAssertEqual(try optionsToJson(["carve-gap": [1, 2]]), #"{"carve-gap":[1,2]}"#)
    }

    func testSlashesInPathsAreNotEscaped() throws {
        XCTAssertEqual(try optionsToJson(["stock": "/tmp/stock.csv"]), #"{"stock":"/tmp/stock.csv"}"#)
    }

    func testAnEmptyOptionNameIsRefused() {
        XCTAssertThrowsError(try optionsToJson([" ": true])) { error in
            XCTAssertEqual(error as? ImageToBricksError, ImageToBricksError("an option name is empty"))
        }
    }
}
