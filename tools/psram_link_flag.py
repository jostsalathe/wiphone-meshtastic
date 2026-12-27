# PlatformIO gives -m... entries in build_flags to the compiler only. The linker needs this one
# too: it selects the toolchain's libc/libm/libstdc++ builds that contain the PSRAM cache fix.
Import("env")

env.Append(LINKFLAGS=["-mfix-esp32-psram-cache-issue"])
