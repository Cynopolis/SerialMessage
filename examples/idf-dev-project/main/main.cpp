/**
 * Minimal ESP-IDF demo for the SerialMessage core parser.
 *
 * The core parser is pure C++ and needs no hardware, so this demo feeds a
 * message through it directly. The Arduino-based drivers in
 * src/hardware-drivers are not used here (see the project CMakeLists.txt for
 * how to enable them).
 */
#include <cinttypes>
#include <cstdio>

#include "message.h"

// A trivial in-memory "serial" source that implements the Message interface.
class LoopbackMessage : public Message<64, 8, 0> {
public:
  void Init(uint32_t baudRate) override { (void)baudRate; }

  void PrintArgs() override {
    for (uint32_t i = 0; i < GetPopulatedArgs(); i++) {
      std::printf("%" PRId32 "%s", GetArgs()[i],
                  (i + 1 < GetPopulatedArgs()) ? ", " : "\n");
    }
  }

  void Feed(const char *data) {
    input = data;
    index = 0;
  }

private:
  char getChar() override { return input[index++]; }

  uint32_t dataAvailable() override { return input[index] != '\0'; }

  const char *input{""};
  uint32_t index{0};
};

extern "C" void app_main(void) {
  LoopbackMessage message;
  message.Init(115200);

  message.Feed("!128,4096,-1;");
  message.Update();

  if (message.IsNewData()) {
    std::printf("received %" PRIu32 " args: ", message.GetPopulatedArgs());
    message.PrintArgs();
    message.ClearNewData();
  } else {
    std::printf("no message received\n");
  }
}