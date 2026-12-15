/**
 * ESP-IDF demo for the SerialMessage binary payload path.
 *
 * A serialized sensor::Reading is wrapped in a length-prefixed frame and
 * fed through the full pipeline: LoopbackByteSource -> LengthPrefixedFraming
 * -> ProtobufCodec -> type-tagged dispatch. The hardware ByteSource adapters
 * in src/hardware-drivers are not used here (see the project CMakeLists.txt
 * for how to enable them).
 */
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "byte-source.h"
#include "callbacks/sized-callback-dispatcher.h"
#include "codecs/protobuf-codec.h"
#include "framing/length-prefix-frame-decoder.h"
#include "message-parser.h"
#include "reading.h"

#include <EmbeddedProto/WriteBufferFixedSize.h>

#include <array>

// A trivial in-memory "serial" source carrying opaque bytes.
class LoopbackByteSource : public ByteSource
{
public:
  /**
   * @brief Make the next bytes served by read() come from this buffer
   * @param data the bytes to serve to the parser; resets the read position
   */
  void Feed(const uint8_t *data, uint32_t length)
  {
    std::memcpy(buffer.data(), data, length > CAPACITY ? CAPACITY : length);
    bufferLength = length > CAPACITY ? CAPACITY : length;
    index = 0;
  }

  /**
   * @brief Check whether fed bytes remain
   * @return true while unread bytes remain in the buffer
   */
  bool available() override { return index < bufferLength; }

  /**
   * @brief Read the next fed byte
   * @return the next byte of the fed buffer
   */
  uint8_t read() override { return buffer[index++]; }

private:
  /**
  * @brief Capacity of the fed-byte buffer.
  */
  static constexpr uint32_t CAPACITY{64};
  /**
  * @brief The bytes currently being served to the parser.
  */
  std::array<uint8_t, CAPACITY> buffer{};
  /**
  * @brief Number of valid bytes in the buffer.
  */
  uint32_t bufferLength{0};
  /**
  * @brief Read position within the buffer.
  */
  uint32_t index{0};
};

/**
 * @brief Application entry point: feeds one length-prefixed protobuf frame
 * through the pipeline and prints whatever the typed handler produces.
 */
extern "C" void app_main(void)
{
  // Serialize a Reading the way a device would put it on the wire.
  sensor::Reading reading;
  reading.set_value(42);
  reading.set_scale(0.25f);

  EmbeddedProto::WriteBufferFixedSize<64> writeBuffer;
  reading.serialize(writeBuffer);

  // Wrap the payload in the length-prefixed wire form [length][payload...].
  std::array<uint8_t, 80> wire{};
  wire[0] = static_cast<uint8_t>(writeBuffer.get_size());
  std::memcpy(wire.data() + 1, writeBuffer.get_data(), writeBuffer.get_size());
  const uint32_t wireLength = writeBuffer.get_size() + 1;

  LoopbackByteSource source;
  LengthPrefixedFraming<128> framing;
  ProtobufCodec<sensor::Reading, 127> codec;
  SizedCallbackDispatcher<1, 2> dispatcher; // 1 args slot, 2 message handlers
  MessageParser parser(source, framing, codec, dispatcher);

  parser.RegisterMessageCallback(callbacks::MakeMessageCallback<sensor::Reading>(
      0, [](const sensor::Reading &message) {
        std::printf("received reading: value=%" PRId32 " scale=%f\n",
                    message.get_value(), static_cast<double>(message.get_scale()));
      }));

  source.Feed(wire.data(), wireLength);
  Messageable::ParseResult result = parser.Update();

  if (result != Messageable::ParseResult::OK)
  {
    std::printf("no message received\n");
  }
}