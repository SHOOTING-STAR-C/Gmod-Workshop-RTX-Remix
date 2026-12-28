# Model Hotloader release evidence

The add-on includes this file when checking the native components installed
with the current package. It decodes the generated JSON and returns the table
of builds and expected binary digests. The caller checks the installed build.

The native manifest generator writes this file together with the corresponding
release record after compilation. Always retain the four matching binaries and
both generated records. Do not alter a digest to accept a different binary.

Reading the table makes no network or disk changes. This is a Lua include with
a return value and no process exit code. The generator and verification steps
are described in [the source guide](../../../source/Source.md).
