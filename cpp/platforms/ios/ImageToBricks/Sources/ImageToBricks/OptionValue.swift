import Foundation

/// The value of one build option. The option names are those of the command line `itb`, the values are written as
/// the C interface reads them (`itb_capi.h`): a number or a text is the option with that value, `true` is an option
/// without a value (`--hollow`), `false` leaves the option out, a list is a list option once per element or the two
/// values of a pair option.
public enum OptionValue: Equatable, Sendable {
    case flag(Bool)
    case integer(Int)
    case number(Double)
    case text(String)
    case list([OptionValue])

    /// The value as a JSON-compatible Foundation object.
    var jsonObject: Any {
        switch self {
        case .flag(let value): return value
        case .integer(let value): return value
        case .number(let value): return value
        case .text(let value): return value
        case .list(let values): return values.map(\.jsonObject)
        }
    }
}

extension OptionValue: ExpressibleByBooleanLiteral {
    public init(booleanLiteral value: Bool) { self = .flag(value) }
}

extension OptionValue: ExpressibleByIntegerLiteral {
    public init(integerLiteral value: Int) { self = .integer(value) }
}

extension OptionValue: ExpressibleByFloatLiteral {
    public init(floatLiteral value: Double) { self = .number(value) }
}

extension OptionValue: ExpressibleByStringLiteral {
    public init(stringLiteral value: String) { self = .text(value) }
}

extension OptionValue: ExpressibleByArrayLiteral {
    public init(arrayLiteral elements: OptionValue...) { self = .list(elements) }
}
