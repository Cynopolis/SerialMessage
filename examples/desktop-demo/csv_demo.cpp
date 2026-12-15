/**
 * Desktop demo for the SerialMessage text command layout ("!id,arg,arg;").
 *
 * Reads standard input as the byte stream and runs the full pipeline:
 * StdinByteSource -> FrameDecoder -> TextArgsCodec -> message-ID dispatch.
 * Type messages like "!128,4096,1;" and press Enter; press Ctrl-D to quit.
 *
 * Builds with examples/desktop-demo (see its CMakeLists.txt); run with
 *   ./csv_demo
 */
#include <cinttypes>
#include <cstdint>
#include <cstdio>

#include "byte-source.h"
#include "callbacks/callback-dispatcher.h"
#include "codecs/text-args-codec.h"
#include "framing/frame-decoder.h"
#include "message-parser.h"

#include <fcntl.h>
#include <unistd.h>

/**
 * @brief A ByteSource over standard input.
 *
 * stdin is set non-blocking so a half-typed message never stalls the pump:
 * Update() drains what has arrived and returns, and the next call picks up
 * the rest. available() peeks one byte into a small latch because a plain
 * read() cannot be undone; the latch also tells end-of-file (Ctrl-D, closed
 * pipe) apart from "no data yet".
 */
class StdinByteSource : public ByteSource
{
public:
  /**
   * @brief Put stdin into non-blocking mode so Update() never stalls on a
   * half-typed message.
   */
  StdinByteSource()
  {
    const int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK);
  }

  /**
   * @brief Check whether a byte is pending on stdin
   * @return true when a byte is available, latching one into the peek
   * buffer if stdin had more
   */
  bool available() override
  {
    if (hasPendingByte)
    {
      return true;
    }
    uint8_t byte{0};
    const ssize_t bytesRead = ::read(STDIN_FILENO, &byte, 1);
    if (bytesRead == 1)
    {
      pendingByte = byte;
      hasPendingByte = true;
      return true;
    }
    if (bytesRead == 0)
    {
      endOfFile = true; // Ctrl-D or a closed pipe
    }
    return false; // EAGAIN (nothing yet) or end of file
  }

  /**
   * @brief Read the next byte from stdin
   * @return the next byte; only called after available() reported data
   */
  uint8_t read() override
  {
    const uint8_t byte = pendingByte;
    hasPendingByte = false;
    return byte;
  }

  /**
   * @brief Check whether stdin has reached end of file
   * @return true when the input is closed (Ctrl-D), meaning the demo
   * should stop
   */
  bool EndOfFile() { return endOfFile; }

private:
  /**
  * @brief The byte latched by the most recent available() peek.
  */
  uint8_t pendingByte{0};
  /**
  * @brief Whether a latched byte is waiting to be read().
  */
  bool hasPendingByte{false};
  /**
  * @brief Whether stdin has been closed.
  */
  bool endOfFile{false};
};

/**
 * @brief Application entry point
 * @return 0 on a clean exit (Ctrl-D), nonzero on a setup failure
 */
int main()
{
  StdinByteSource source;
  FrameDecoder<64> framing;
  TextArgsCodec<8, 64> codec;
  CallbackDispatcher<4> dispatcher;
  MessageParser parser(source, framing, codec, dispatcher);

  parser.RegisterCallback({128, [](const ArgsResult &args) {
    std::printf("  -> handler for id 128 saw %" PRIu32 " args\n",
                static_cast<uint32_t>(args.size()));
  }});

  std::printf("type messages like \"!128,4096,1;\" and press Enter (Ctrl-D quits)\n");

  while (true)
  {
    const Messageable::ParseResult result = parser.Update();
    switch (result)
    {
    case Messageable::ParseResult::OK:
      std::printf("received %" PRIu32 " args: ", parser.GetPopulatedArgs());
      for (uint32_t i = 0; i < parser.GetPopulatedArgs(); i++)
      {
        std::printf("%" PRId32 "%s", parser.GetArgs()[i],
                    (i + 1 < parser.GetPopulatedArgs()) ? ", " : "\n");
      }
      break;
    case Messageable::ParseResult::EMPTY_PAYLOAD:
      std::printf("empty frame (\"!;\")\n");
      break;
    case Messageable::ParseResult::TOO_MANY_ARGS:
      std::printf("frame dropped: more args than the codec holds\n");
      break;
    case Messageable::ParseResult::PARSE_ERROR:
      std::printf("frame dropped: undecodable payload\n");
      break;
    case Messageable::ParseResult::FRAME_TOO_LARGE:
      std::printf("frame dropped: larger than the codec's capacity\n");
      break;
    case Messageable::ParseResult::NO_DATA:
      if (source.EndOfFile())
      {
        return 0;
      }
      usleep(1000); // nothing arrived; yield instead of spinning
      break;
    }
  }
}