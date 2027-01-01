import Foundation

/// A build that failed, with the message of the C++ code (the same text the command line `itb` prints).
public struct ImageToBricksError: Error, LocalizedError, Equatable {
    public let message: String

    public init(_ message: String) {
        self.message = message
    }

    public var errorDescription: String? { message }
}
