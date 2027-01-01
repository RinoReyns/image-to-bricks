import XCTest

@testable import ImageToBricks

final class ModelFingerprintTests: XCTestCase {
    private let firstBrick = #"{"x":1,"y":2,"z":3,"w":1,"d":2,"h_plates":3,"color":6,"notch":-1}"#
    private let secondBrick = #"{"x":0,"y":0,"z":0,"w":2,"d":4,"h_plates":1,"color":3,"notch":-1}"#

    private func model(with bricks: String...) -> String {
        #"{"bricks": [\#(bricks.joined(separator: ","))], "accents": []}"#
    }

    func testTheFingerprintIsTheSha256OfTheSortedPieceLines() throws {
        // Python: sha256("0 0 0 2 4 1 3 -1\n1 2 3 1 2 3 6 -1\n")
        XCTAssertEqual(
            try ModelFingerprint.ofModelJson(model(with: firstBrick, secondBrick)),
            "ef442d3222a466a7787d144392fb6d107cd08f13d7336f03bd3743ce6a76d88f")
    }

    func testTheOrderOfThePiecesDoesNotMatter() throws {
        XCTAssertEqual(
            try ModelFingerprint.ofModelJson(model(with: firstBrick, secondBrick)),
            try ModelFingerprint.ofModelJson(model(with: secondBrick, firstBrick)))
    }

    func testADifferentPieceChangesTheFingerprint() throws {
        let moved = firstBrick.replacingOccurrences(of: #""x":1"#, with: #""x":5"#)
        XCTAssertNotEqual(
            try ModelFingerprint.ofModelJson(model(with: firstBrick, secondBrick)),
            try ModelFingerprint.ofModelJson(model(with: moved, secondBrick)))
    }
}
