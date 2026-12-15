/**
 * ESP-IDF demo for the SerialMessage text command layout ("!id,arg,arg;").
 *
 * A CSV-style frame is fed through the pipeline: LoopbackByteSource ->
 * FrameDecoder -> CsvCodec -> message-ID dispatch. The core parser is
 * pure C++ and needs no hardware, so this demo feeds a message through it
 * directly. The hardware ByteSource adapters in src/hardware-drivers are not
 * used here (see the project CMakeLists.txt for how to enable them).
 */
#include <cinttypes>
#include <cstdint>
#include <cstdio>

#include "byte-source.h"
#include "callbacks/sized-callback-dispatcher.h"
#include "codecs/csv-codec.h"
#include "framing/frame-decoder.h"
#include "message-parser.h"
#include "messageable.h"

// A trivial in-memory "serial" source that implements the ByteSource interface.
class LoopbackByteSource : public ByteSource
{
public:
  /**
   * @brief Make the next bytes served by read() come from this string
   * @param data the bytes to serve to the parser
   */
  void Feed(const char *data)
  {
    input = data;
    index = 0;
  }

  /**
   * @brief Check whether fed bytes remain
   * @return true while unread bytes remain in the string
   */
  bool available() override { return input[index] != '\0'; }

  /**
   * @brief Read the next fed byte
   * @return the next byte of the fed string
   */
  uint8_t read() override { return static_cast<uint8_t>(input[index++]); }

private:
  /**
  * @brief The string currently being served to the parser.
  */
  const char *input{""};
  /**
  * @brief Read position within the fed string.
  */
  uint32_t index{0};
};

/**
 * @brief Application entry point: feeds one text frame through the pipeline
 * and prints whatever the handler dispatch produces.
 */
extern "C" void app_main(void)
{
  LoopbackByteSource source;
  FrameDecoder<64> framing;
  CsvCodec<8, 64> codec;
  SizedCallbackDispatcher<1> dispatcher;
  MessageParser parser(source, framing, codec, dispatcher);

  // The callback is the only consumer of the decoded args: it receives the
  // payload by reference as the frame is dispatched.
  parser.RegisterCallback(callbacks::Callback{128, [](const callbacks::ArgsResult &args)
                          {
                            std::printf("received %zu args:", args.size());
                            for (const int32_t arg : args)
                            {
                              std::printf(" %" PRId32, arg);
                            }
                            std::printf("\n");
                          }});

  source.Feed("!128,4096,-1;");
  if (parser.Update() != Messageable::ParseResult::OK)
  {
    std::printf("no message received\n");
  }
}