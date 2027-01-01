import ImageToBricks

/// The few options the test app offers, with the limits of the stepper.
struct BuildSettings: Equatable {
    static let defaultTargetStuds = 12
    static let targetStudsRange = 4...48
    static let hollowShellStuds = 2

    var targetStuds = defaultTargetStuds
    var hollow = true
    var makePdf = true

    /// The options of `ImageToBricks.build`.
    ///
    /// - Parameter rotateXDegrees: the turn round the x axis that stands the model up (90 for the bundled samples).
    func toOptions(rotateXDegrees: Int) -> [String: OptionValue] {
        var options: [String: OptionValue] = [
            "target-studs": .integer(targetStuds),
            "rotate-x": .integer(rotateXDegrees),
            "hollow": .flag(hollow),
            "pdf": .flag(makePdf),
            "no-views": true,
        ]
        if hollow {
            options["shell"] = .integer(Self.hollowShellStuds)
        }
        return options
    }
}
