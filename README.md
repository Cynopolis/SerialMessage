# Welcome!

The point of this library is to allow anyone to receive and parse numerical data over a serial message.

The format of an acceptable message is:
`!aaa...,bbb...,c...,...;`

IE: `!128,4096,1;`
All arguments in the message must be an integer and can be no bigger than a 32-bit int. (Negative numbers are also accepted).

All messages must also begin with an `!` and end with an `;`.

## Usage

A parser is composed at construction from a byte source (the transport), a framing layer, a payload codec, and a dispatch table — the caller owns them all and the parser references them. Hardware adapters implement the `ByteSource` interface: `SerialByteSource`, `BluetoothByteSource`, and `UsbByteSource`.

```cpp
#include "message-parser.h"
#include "codecs/text-args-codec.h"
#include "framing/frame-decoder.h"
#include "callbacks/callback-dispatcher.h"
#include "serial-byte-source.h" // or your transport's adapter

SerialByteSource serialSource(Serial, 115200);
FrameDecoder<100> framing;                    // !...; framing, 100-byte buffer
TextArgsCodec<5, 100> codec;                   // up to 5 int32 args
CallbackDispatcher<2> dispatcher;       // up to 2 handlers
MessageParser parser(serialSource, framing, codec, dispatcher);

void setup() {
  serialSource.Init();
}

void loop() {
  ParseResult result = parser.Update();
  if (result == ParseResult::OK) {
    // parser.GetArgs()[i] for i in [0, parser.GetPopulatedArgs())
  }
  // Other results: NO_DATA (nothing arrived), EMPTY_PAYLOAD ("!;"),
  // TOO_MANY_ARGS (frame exceeded the codec's capacity and was dropped).
}
```

Instead of polling, register callbacks keyed by message ID (the first argument):

```cpp
parser.RegisterCallback({128, [](const ArgsResult &result) {
  // result is a std::span<const int32_t> over the decoded arguments
}});
```

Handlers are `std::function`, so they can capture state. Note the project bans the heap: keep captures small so they stay within the standard library's inline storage.

The collaborator template parameters choose how much memory is statically allocated at compile time: `FRAME_CAPACITY` (frame buffer; the longest intact frame is one character less), `MAX_ARGS` (argument count), and `MAX_CALLBACKS` (dispatch table size). If either of the first two is too small, received values saturate or the frame is dropped with `ParseResult::TOO_MANY_ARGS`.

The layers are interfaces (`Framing`, `PayloadCodec`, `Dispatcher`), so a different wire format — say a protobuf codec behind length-prefixed framing — swaps in without touching the parser.

Code that only needs to pump and dispatch can hold `Messageable` pointers or references; the concrete `MessageParser` is only needed for construction.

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
cmake -S . -B build -DSERIALMESSAGE_BUILD_HARDWARE_DRIVERS=ON -DSERIALMESSAGE_BUILD_TESTS=ON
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

`idf_component.yml` at the repository root makes this an ESP-IDF managed component (name: `serial-message`). The root `CMakeLists.txt` detects component mode and registers the core parser, which is pure C++20 (`std::span`) with no IDF dependencies. See `examples/idf-dev-project` for a development project that builds against the repository via `EXTRA_COMPONENT_DIRS`.

The Arduino-based hardware drivers in `src/hardware-drivers` are only compiled when the application project passes `-DSERIALMESSAGE_BUILD_HARDWARE_DRIVERS=ON` and provides the Arduino core (e.g. `espressif/arduino-esp32`) as its own dependency.

## Unit Tests

The unit tests (Catch2) cover the core parser and the `Messageable` interface. They build on the desktop CMake path only.

Configure and build with tests enabled:

```sh
cmake -S . -B build -DSERIALMESSAGE_BUILD_TESTS=ON
cmake --build build
```

The first configure downloads Catch2 via `FetchContent`, so it needs network access once; subsequent builds reuse the cached copy in `build/_deps`.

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

The library requires C++20 (`std::span`); the tests build with the same standard.