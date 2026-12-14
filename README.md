# Welcome!

The point of this library is to allow anyone to recieve and parse numerical data over a serial message. 

The format of an acceptable message is:
`!aaa...,bbb...,c...,...;`

IE: `!128,4096,1;`
All arguments in the message must be an integer and can be no bigger than a 32-bit int. (Negative numbers are also accepted).

All messages must also begin with an `!` and end with an `;`.

Setting up a Message object is easy and all message objects are more or less interchangeable. (There are some caveats to this especially regarding TelnetMessage and its complexity)

Simply create a message object like the SerialMessage one below:

`SerialMessage<100, 5> message(&Serial);`

Also be sure to call the Init() function for the corresponding Message object. This is **required** in order for the message object to function.

For the `TelnetMessage` object you will need to provide a callback function. it is strongly reocmmended that you use this one:
`[](String data){wifiMessage.SetString(data.c_str());}`

All message objects take in a `<MAX_BUFFER_SIZE, MAX_NUMBER_OF_ARGUMENTS>` as part of their definition. This allows you to choose how much memory you want to statically allocate to one of these objects at compile time. If you know that you are going to be sending huge messages with lots of arguments then you should increase the buffer size and number of arguments to something large. If either of these values are too small, then the values that the message object will recieve will be truncated and could result in invalid messages.

## Packaging

The repository is packaged for three ecosystems:

### Arduino / PlatformIO

`library.properties` (Arduino Library Manager) and `library.json` (PlatformIO registry) are kept in sync at the repository root. In a PlatformIO project:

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
find_package(SerialMessage 1.0 REQUIRED)
target_link_libraries(app PRIVATE SerialMessage::message-intf)
```

(Only the core parser is exported; the hardware drivers need an Arduino toolchain.)

### ESP-IDF component

`idf_component.yml` at the repository root makes this an ESP-IDF managed component (name: `serial-message`). The root `CMakeLists.txt` detects component mode and registers the core parser, which is pure C++11 with no IDF dependencies. See `examples/idf-dev-project` for a development project that builds against the repository via `EXTRA_COMPONENT_DIRS`.

The Arduino-based hardware drivers in `src/hardware-drivers` are only compiled when the application project passes `-DSERIALMESSAGE_BUILD_HARDWARE_DRIVERS=ON` and provides the Arduino core (e.g. `espressif/arduino-esp32`) and, for the telnet driver, an esp-telnet component as its own dependencies.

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

The tests are C++17; the library itself remains C++11-compatible.