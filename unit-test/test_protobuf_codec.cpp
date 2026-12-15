/**
 * @file test_protobuf_codec.cpp
 * @brief Tests for the ProtobufCodec payload layer and the full binary
 * pipeline: length-prefixed framing, protobuf decoding, and type-tagged
 * dispatch through the parser.
 *
 * The message type comes from unit-test/test-messages/reading.proto,
 * generated with the Embedded Proto protoc plugin and committed so the
 * tests build without a protobuf toolchain. To regenerate after editing
 * the proto (protoc 27.x and the plugin per the Embedded Proto 4.0 docs):
 *
 *   protoc -I unit-test/test-messages \
 *     --plugin=protoc-gen-eams=<path-to>/protoc-gen-eams \
 *     --eams_out=unit-test/test-messages unit-test/test-messages/reading.proto
 */
#include <catch2/catch_test_macros.hpp>

#include "callbacks/callback-dispatcher.h"
#include "codecs/protobuf-codec.h"
#include "framing/length-prefix-frame-decoder.h"
#include "loopback_byte_source.h"
#include "message-parser.h"
#include "reading.h"

#include <EmbeddedProto/WriteBufferFixedSize.h>

#include <cstdint>
#include <vector>

using SensorReadingCodec = ProtobufCodec<sensor::Reading, 64>;

namespace
{
/**
 * @brief Serialize a Reading the way a device would put it on the wire
 * @param value the message's value field
 * @param scale the message's scale field
 * @return the protobuf wire-format bytes
 */
std::vector<uint8_t> encodeReading(int32_t value, float scale)
{
  sensor::Reading reading;
  reading.set_value(value);
  reading.set_scale(scale);

  EmbeddedProto::WriteBufferFixedSize<64> writeBuffer;
  reading.serialize(writeBuffer);

  return std::vector<uint8_t>(writeBuffer.get_data(),
                              writeBuffer.get_data() + writeBuffer.get_size());
}
} // namespace

TEST_CASE("A wire-format frame decodes into the message", "[protobuf]")
{
  SensorReadingCodec codec;
  const std::vector<uint8_t> bytes = encodeReading(7, 1.5f);

  REQUIRE(codec.Decode(bytes.data(), static_cast<uint32_t>(bytes.size())) ==
          Messageable::ParseResult::OK);

  const auto *message = static_cast<const sensor::Reading *>(codec.Message());
  REQUIRE(message != nullptr);
  REQUIRE(message->get_value() == 7);
  REQUIRE(message->get_scale() == 1.5f);
}

TEST_CASE("Routing metadata identifies the message type", "[protobuf]")
{
  SensorReadingCodec codec;

  REQUIRE(codec.MessageId() == 0); // type routing, no ID convention
  REQUIRE(codec.MessageType() ==
          MessageTypeTag<sensor::Reading>::Value());
}

TEST_CASE("A malformed frame reports PARSE_ERROR", "[protobuf]")
{
  SensorReadingCodec codec;

  // A field tag announcing a varint with no value bytes follows: the
  // deserializer runs out of buffer mid-field.
  const std::vector<uint8_t> truncated{0x08};

  REQUIRE(codec.Decode(truncated.data(), truncated.size()) == Messageable::ParseResult::PARSE_ERROR);
}

TEST_CASE("An oversized frame reports FRAME_TOO_LARGE", "[protobuf]")
{
  SensorReadingCodec codec; // capacity 64
  const std::vector<uint8_t> oversized(65, 0x41);

  REQUIRE(codec.Decode(oversized.data(), oversized.size()) == Messageable::ParseResult::FRAME_TOO_LARGE);

  // Exactly at capacity is accepted (and may still fail to parse).
  const std::vector<uint8_t> atCapacity(64, 0x41);
  REQUIRE(codec.Decode(atCapacity.data(), atCapacity.size()) != Messageable::ParseResult::FRAME_TOO_LARGE);
}

TEST_CASE("Decoding a new frame replaces the previous message", "[protobuf]")
{
  SensorReadingCodec codec;
  const std::vector<uint8_t> first = encodeReading(1, 2.0f);
  const std::vector<uint8_t> second = encodeReading(9, 3.5f);

  REQUIRE(codec.Decode(first.data(), static_cast<uint32_t>(first.size())) ==
          Messageable::ParseResult::OK);
  REQUIRE(codec.Decode(second.data(), static_cast<uint32_t>(second.size())) ==
          Messageable::ParseResult::OK);

  const auto *message = static_cast<const sensor::Reading *>(codec.Message());
  REQUIRE(message->get_value() == 9);
  REQUIRE(message->get_scale() == 3.5f);
}

// The full binary pipeline: [length][protobuf bytes] on the wire, typed
// handler at the other end.
TEST_CASE("Length-prefixed protobuf frames dispatch end to end", "[protobuf][pipeline]")
{
  LoopbackByteSource source;
  LengthPrefixedFraming<128> framing;
  SensorReadingCodec codec;
  CallbackDispatcher<1, 2> dispatcher;
  MessageParser parser{source, framing, codec, dispatcher};

  sensor::Reading received{};
  bool called = false;
  REQUIRE(parser.RegisterMessageCallback(MakeMessageCallback<sensor::Reading>(
      0, [&received, &called](const sensor::Reading &message) {
        received = message;
        called = true;
      })));

  const std::vector<uint8_t> payload = encodeReading(42, 0.25f);
  std::vector<uint8_t> wire;
  wire.push_back(static_cast<uint8_t>(payload.size()));
  wire.insert(wire.end(), payload.begin(), payload.end());

  source.FeedBytes(wire);
  REQUIRE(parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(called);
  REQUIRE(received.get_value() == 42);
  REQUIRE(received.get_scale() == 0.25f);
}