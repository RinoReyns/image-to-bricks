#ifndef ITB_CAPI_ITB_CAPI_H
#define ITB_CAPI_ITB_CAPI_H

/**
 * @file
 * The C interface of the C++ build: one function that does what the command line `itb` does, for programs that cannot
 * call C++ (the Kotlin and Swift apps, Python's ctypes). Plain C: no C++ type crosses it, and no exception leaves it.
 *
 * Every string is UTF-8 and ends with a zero byte. A call that fails returns NULL; `itb_last_error()` then says why.
 * The strings that the library returns belong to the library: they stay valid until the next call of this library
 * from the same thread, so copy what you need (the Kotlin, Swift and Python bindings copy at once). Nothing has to be
 * released. Results and errors are kept per thread, but one process should build one model at a time.
 */

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) && defined(ITB_CAPI_SHARED)
#define ITB_CAPI_EXPORT __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define ITB_CAPI_EXPORT __attribute__((visibility("default")))
#else
#define ITB_CAPI_EXPORT
#endif

/**
 * Builds a model from a GLB file and writes its files, as `itb <glb_path> <options> --outdir <outdir>` does.
 *
 * `options_json` is one JSON object (or NULL, or an empty string, for no options). Its keys are the option names of
 * the command line, with or without the leading dashes ("--target-studs" or "target-studs"); the same code that reads
 * the command line reads the values, so a value is refused with the command line's message. A value is
 *  - a number or a string: the option with that value ("target-studs": 32, "base-shape": "rounded"),
 *  - true: an option without a value (`--hollow`), false or null: the option is left out,
 *  - an array: a list option once per element (`--paint`), or a pair option with its two values (`--carve-gap`).
 * `--outdir` is not an option here: the folder is the third argument.
 *
 * @param glb_path the model file.
 * @param options_json the options, as above.
 * @param outdir the output folder; made when missing.
 * @return a JSON object {"pieces": N, "layers": N, "files": [...], "warnings": [...]}: the piece count of the model,
 *         its plate layers, the files below `outdir` (paths relative to it, with "/") and the lines of the run that
 *         contain "WARNING". NULL when the build failed.
 */
ITB_CAPI_EXPORT const char* itb_build(const char* glb_path, const char* options_json, const char* outdir);

/**
 * The message of the last call of this thread that failed.
 *
 * @return the message, or an empty string after a call that worked.
 */
// NOLINTNEXTLINE(modernize-redundant-void-arg): this header is C too, where () is not a prototype
ITB_CAPI_EXPORT const char* itb_last_error(void);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // ITB_CAPI_ITB_CAPI_H
