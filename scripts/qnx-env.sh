# Shared QNX environment for Linux cross-builds.
export QNX_TARGET=${BB10_TOOLCHAIN:?Set BB10_TOOLCHAIN to the qnx800 prefix}
export QNX_HOST="$QNX_TARGET/x86_64-linux"
export QNX_ARCH=armle-v7 QNX_ABI=arm-blackberry-qnx8eabi
export QNX_INC="$QNX_TARGET/include" QNX_BIN="$QNX_TARGET/bin"
export QNX_PREBUILT="$QNX_TARGET/$QNX_ABI"
export QNX_PREBUILT_BIN="$QNX_HOST/$QNX_ABI/bin"
export QNX_PREBUILT_LIBEXEC="$QNX_HOST/$QNX_ABI/lib"
export QNX_PREBUILT_GCCLIB="$QNX_PREBUILT_LIBEXEC/gcc/$QNX_ABI/9.3.0"
export PATH="$QNX_BIN:$QNX_PREBUILT_BIN:$PATH"
