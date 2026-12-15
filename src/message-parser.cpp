#include "message-parser.h"

MessageParser::MessageParser(ByteSource &byteSource, Framing &framing, FrameCodec &codec,
                             Dispatcher &callbackDispatcher)
    : byteSource(byteSource), framing(framing), codec(codec), argsCodec(nullptr),
      callbackDispatcher(callbackDispatcher)
{
}

MessageParser::MessageParser(ByteSource &byteSource, Framing &framing, PayloadCodec &codec,
                             Dispatcher &callbackDispatcher)
    : byteSource(byteSource), framing(framing), codec(codec), argsCodec(&codec),
      callbackDispatcher(callbackDispatcher)
{
}

Messageable::ParseResult MessageParser::Update()
{
  // Loop through any available data and parse them into usable messages. We set a limit on the
  // maximum number of frames that can be decoded in one update call to prevent the watchdog timer
  // from crashing the device.
  ParseResult outcome = ParseResult::NO_DATA;
  uint32_t framesDecoded = 0;
  while (framesDecoded < MAX_FRAMES_PER_UPDATE && pumpSourceIntoFraming())
  {
    outcome = decodeFrame();
    if (outcome == ParseResult::OK)
    {
      outcome = dispatchDecodedFrame();
    }
    framesDecoded++;
  }
  return outcome;
}

bool MessageParser::pumpSourceIntoFraming()
{
  // Pump bytes into a frame until the frame ends or we hit our byte limit for this tick.
  uint32_t bytesPumped = 0;
  while (!framing.FrameReady() && bytesPumped < MAX_BYTES_PER_PUMP && byteSource.available())
  {
    framing.ProcessByte(byteSource.read());
    bytesPumped++;
  }
  return framing.FrameReady();
}

Messageable::ParseResult MessageParser::decodeFrame()
{
  // The codec reports the outcome in the parser's own result type, so the
  // status flows through untouched.
  const Messageable::ParseResult status = codec.Decode(framing.FrameData(), framing.FrameLength());
  framing.ClearFrame();
  return status;
}

Messageable::ParseResult MessageParser::dispatchDecodedFrame()
{
  if (codec.MessageType() != nullptr)
  {
    // Message-style codec: the decoded object travels type-erased; the
    // dispatcher invokes only handlers registered for its type tag.
    callbackDispatcher.DispatchMessage(codec.Message(), codec.MessageType());
    return ParseResult::OK;
  }

  const ArgsResult result = argsCodec->Args();
  callbackDispatcher.Dispatch(result, codec.MessageId());
  return result.size() > 0 ? ParseResult::OK : ParseResult::EMPTY_PAYLOAD;
}

std::span<const int32_t> MessageParser::GetArgs()
{
  return argsCodec != nullptr ? argsCodec->Args() : std::span<const int32_t>{};
}

uint32_t MessageParser::GetMaxArgs() { return argsCodec != nullptr ? argsCodec->MaxArgs() : 0; }

uint32_t MessageParser::GetPopulatedArgs()
{
  return argsCodec != nullptr ? static_cast<uint32_t>(argsCodec->Args().size()) : 0;
}

bool MessageParser::RegisterCallback(const Callback &callback)
{
  return callbackDispatcher.Register(callback);
}