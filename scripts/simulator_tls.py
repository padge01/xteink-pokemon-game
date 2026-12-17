"""Use the simulator TLS adapter without modifying the SDK implementation."""
Import("env")

import sys

# The simulator library supplies the same SecureClient API using host OpenSSL.
# Omit the SDK implementation only in the simulator environments that load us.
env.AddBuildMiddleware(lambda env, node: None, "*/SecureNet/src/SecureClient.cpp")

# Third-party C libraries such as QRCode still typedef bool, which GCC 15+/16+
# rejects under its default C23 mode.
env.Append(CFLAGS=["-std=gnu17"])

# AnimatedGIF gates its non-Arduino Linux path on uppercase __LINUX__ rather
# than standard __linux__.
if sys.platform.startswith("linux"):
    env.Append(CPPDEFINES=["__LINUX__"])
