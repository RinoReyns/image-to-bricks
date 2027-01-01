import CryptoKit
import Foundation

/// The canonical fingerprint of a build: the SHA-256 of the sorted piece lines "x y z w d h_plates colour notch", one
/// per line, each ended by a newline. It is the same on every platform, so it shows that a phone builds what a desktop
/// builds (docs/cpp_port/PLAN.md, 4.1, level 3).
public enum ModelFingerprint {
    /// - Parameter modelJson: the text of the model file of a build (`BuildResult.modelJson`).
    /// - Returns: the fingerprint as 64 lowercase hex digits.
    public static func ofModelJson(_ modelJson: String) throws -> String {
        let model = try JSONDecoder().decode(Model.self, from: Data(modelJson.utf8))
        let text = model.bricks.map(\.line).sorted().map { "\($0)\n" }.joined()
        return SHA256.hash(data: Data(text.utf8)).map { String(format: "%02x", $0) }.joined()
    }

    private struct Model: Decodable {
        let bricks: [Piece]
    }

    private struct Piece: Decodable {
        let x: Int, y: Int, z: Int, w: Int, d: Int, hPlates: Int, color: Int, notch: Int

        enum CodingKeys: String, CodingKey {
            case x, y, z, w, d, hPlates = "h_plates", color, notch
        }

        var line: String { "\(x) \(y) \(z) \(w) \(d) \(hPlates) \(color) \(notch)" }
    }
}
