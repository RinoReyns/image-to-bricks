import ItbCapi

/// The two functions of the C interface. The strings of the C interface live until the next call of the same thread,
/// so `build` and `lastError` must run on the same thread.
protocol NativeBuilder {
    /// - Returns: the report JSON, or nil when the build failed.
    func build(glbPath: String, optionsJson: String, outDir: String) -> String?

    /// - Returns: the message of the last call of this thread that failed.
    func lastError() -> String
}

/// The real C interface, `itb_capi.h`.
struct CApiBuilder: NativeBuilder {
    func build(glbPath: String, optionsJson: String, outDir: String) -> String? {
        guard let report = itb_build(glbPath, optionsJson, outDir) else { return nil }
        return String(cString: report)
    }

    func lastError() -> String {
        guard let message = itb_last_error() else { return "" }
        return String(cString: message)
    }
}
