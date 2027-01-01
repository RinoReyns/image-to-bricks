import Foundation

/// Writes build options as the JSON object of the C interface; the keys are sorted, so one set of options always
/// gives the same text.
///
/// - Parameter options: the options by name (`"target-studs": 12`), with or without the leading dashes.
/// - Returns: the JSON text.
/// - Throws: `ImageToBricksError` when an option name is empty.
func optionsToJson(_ options: [String: OptionValue]) throws -> String {
    var jsonOptions: [String: Any] = [:]
    for (name, value) in options {
        guard !name.trimmingCharacters(in: .whitespaces).isEmpty else {
            throw ImageToBricksError("an option name is empty")
        }
        jsonOptions[name] = value.jsonObject
    }
    let data = try JSONSerialization.data(withJSONObject: jsonOptions, options: [.sortedKeys, .withoutEscapingSlashes])
    return String(decoding: data, as: UTF8.self)
}
