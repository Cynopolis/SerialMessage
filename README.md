# About
Serial message is a library that allows you to send and receive pre-determined messages over any serial link. The library natively supports serial, usb, and bluetooth classic. It's designed to be easily extensible and support any communication format that can be serialized. The library also supports extending it with different communication protocols. 

# Requirements
You will need to compile this library for C++20 because of std::span

# Protocols
## CSV
The most basic protocol is CSV which looks like this:

`!aaa...,bbb...,c...,...;`

IE: `!128,4096,1;`
All arguments in the message must be an integer and can be no bigger than a 32-bit int. (Negative numbers are also accepted).

All messages must also begin with an `!` and end with an `;`.

```cpp
#include "message-parser.h"
#include "codecs/csv-codec.h"
#include "framing/frame-decoder.h"
#include "callbacks/sized-callback-dispatcher.h"

SerialByteSource serialSource(Serial, 115200);
FrameDecoder<128> framing;                 // splits "!id,args...;", 128-byte buffer
CsvCodec<8, 64> codec;                // up to 8 int32 args per frame
SizedCallbackDispatcher<4> dispatcher;          // 4 handlers, matched by message ID
MessageParser parser(serialSource, framing, codec, dispatcher);

parser.RegisterCallback({128, [](const callbacks::ArgsResult &args) {
  // args[0], args[1], ... — the ints decoded from "!128,4096,1;"
}});
```

## Protobuf

For structured or binary payloads there is a second dispatch channel, keyed by message *type* instead of message ID:

```cpp
#include "message-parser.h"
#include "codecs/protobuf-codec.h"
#include "framing/length-prefix-frame-decoder.h"
#include "callbacks/sized-callback-dispatcher.h"

SerialByteSource serialSource(Serial, 115200);
LengthPrefixedFraming<128> framing;          // [length][payload], 128-byte buffer
ProtobufCodec<sensor::Reading, 127> codec;   // generated Embedded Proto message
SizedCallbackDispatcher<1, 4> dispatcher;         // 1 args slot, 4 message handlers
MessageParser parser(serialSource, framing, codec, dispatcher);

parser.RegisterMessageCallback(callbacks::MakeMessageCallback<sensor::Reading>(
    0, [](const sensor::Reading &reading) {
      // reading.get_value(), reading.get_scale(), ...
    }));
```

`ProtobufCodec` needs the Embedded Proto headers on the include path: in a CMake build, configure with `-DSERIALMESSAGE_BUILD_PROTOBUF_CODEC=ON`; in an ESP-IDF component build, add Embedded Proto (and the `protoc` codegen step for your `.proto` files) to your project yourself.

The two channels are independent: a dispatcher holds separate fixed-size tables for argument handlers (matched by message ID) and message handlers (matched by type tag), and a parser routes each frame down exactly one of them depending on its codec.

## Packaging

The repository is packaged for three ecosystems:

### PlatformIO

`library.json` (PlatformIO registry) is kept in sync at the repository
root (see the `VERSION` file and `scripts/sync_version.py`). Only the core
parser is built: the `srcFilter` excludes `src/hardware-drivers` (the
Arduino-based adapters need platform-specific headers); include them
yourself if your platform provides them. In a
PlatformIO project:

```ini
lib_deps = https://github.com/Cynopolis/SerialMessage.git
```

### Standalone CMake

The root `CMakeLists.txt` builds a normal CMake project:

```sh
cmake -S . -B build -G Ninja -DSERIALMESSAGE_BUILD_HARDWARE_DRIVERS=ON -DSERIALMESSAGE_BUILD_TESTS=ON
cmake --build build
```

Off an Arduino toolchain the hardware drivers are compiled against the fake Arduino headers in `unit-test/arduino-fake`. After `cmake --install`, consuming projects can use:

```cmake
find_package(SerialMessage 2.0 REQUIRED)
target_link_libraries(app PRIVATE SerialMessage::message-parser)
```

(`message-parser` carries the interface header-only `message-intf` along; the static library holds `MessageParser`'s implementation, so link it rather than `message-intf` alone.)

(Only the core parser is exported; the hardware drivers need an Arduino toolchain.)

### ESP-IDF component

`idf_component.yml` at the repository root makes this an ESP-IDF managed component (name: `serial-message`). The root `CMakeLists.txt` detects component mode and registers the core parser, which is pure C++20 (`std::span`) with no IDF dependencies. Two demo projects build against the repository via `EXTRA_COMPONENT_DIRS`:

- `examples/csv-demo` — the text command layout (`!id,arg,arg;`) through `FrameDecoder` + `CsvCodec`.
- `examples/protobuf-demo` — the binary path: `LengthPrefixedFraming` + `ProtobufCodec` + type-tagged dispatch (fetches the Embedded Proto headers on first configure).

For running on a PC instead of a microcontroller, `examples/desktop-demo` builds two native executables against the library (the parser is pure C++ and hardware-free):

```sh
cmake -S examples/desktop-demo -B build/desktop-demo -G Ninja
cmake --build build/desktop-demo
./build/desktop-demo/csv_demo        # interactive: type "!128,4096,1;" over stdin
./build/desktop-demo/protobuf_demo   # self-contained: encode, frame, decode, print
```

The Arduino-based hardware drivers in `src/hardware-drivers` are only compiled when the application project passes `-DSERIALMESSAGE_BUILD_HARDWARE_DRIVERS=ON` and provides the Arduino core (e.g. `espressif/arduino-esp32`) as its own dependency.

## Unit Tests

The unit tests (Catch2) cover the core parser and the `Messageable` interface. They build on the desktop CMake path only.

Configure and build with tests enabled:

```sh
cmake -S . -B build -G Ninja -DSERIALMESSAGE_BUILD_TESTS=ON
cmake --build build
```

The first configure downloads Catch2 via `FetchContent`, so it needs network access once; subsequent builds reuse the cached copy in `build/_deps`.

The protobuf codec tests are opt-in: add `-DSERIALMESSAGE_BUILD_PROTOBUF_CODEC=ON` to also build `test_protobuf_codec.cpp`, which fetches the Embedded Proto 4.0 headers on first configure. The test message (`unit-test/test-messages/reading.h`) is generated and committed, so no protobuf toolchain is needed.

Run the tests with CTest:

```sh
ctest --test-dir build --output-on-failure
```

Or run the Catch2 binary directly (supports the usual Catch2 filtering, e.g. by tag):

```sh
./build/unit-test/serialmessage-tests            # run everything
./build/unit-test/serialmessage-tests "[parser]" # only parser tests
./build/unit-test/serialmessage-tests --list-tests
```