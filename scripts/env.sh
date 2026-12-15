export OO_PS4_TOOLCHAIN="$HOME/ps4/openorbis"
export PATH="$OO_PS4_TOOLCHAIN/bin/linux:$PATH"
# The bundled .NET 3.0 PKG tool needs invariant globalization and OpenSSL 1.1.
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1
export LD_LIBRARY_PATH="$HOME/ps4/openssl11/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
