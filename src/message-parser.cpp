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
  // Decode and dispatch every complete frame found in one pump: a burst of
  // back-to-back frames buffered in the transport is delivered together, and
  // the returned result describes the last frame decoded (GetArgs() reflects
  // that same frame). Bytes after the last complete frame stay in the source
  // for the next Update().
  ParseResult outcome = ParseResult::NO_DATA;
  while (pumpSourceIntoFraming())
  {
    outcome = decodeFrame();
    if (outcome == ParseResult::OK)
    {
      outcome = dispatchDecodedFrame();
    }
  }
  return outcome;
}

bool MessageParser::pumpSourceIntoFraming()
{
  while (!framing.FrameReady() && byteSource.available())
  {
    framing.ProcessByte(byteSource.read());
  }
  return framing.FrameReady();
}

Messageable::ParseResult MessageParser::decodeFrame()
{
  const DecodeStatus status = codec.Decode(framing.FrameData(), framing.FrameLength());
  framing.ClearFrame();
  switch (status)
  {
  case DecodeStatus::OK:
    return ParseResult::OK;
  case DecodeStatus::TOO_MANY_ARGS:
    // Dropped frames report their reason instead of silently truncating.
    return ParseResult::TOO_MANY_ARGS;
  case DecodeStatus::FRAME_TOO_LARGE:
    return ParseResult::FRAME_TOO_LARGE;
  case DecodeStatus::PARSE_ERROR:
  default:
    return ParseResult::PARSE_ERROR;
  }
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

uint32_t MessageParser::GetMaxArgs()
{
  return argsCodec != nullptr ? argsCodec->MaxArgs() : 0;
}

uint32_t MessageParser::GetPopulatedArgs()
{
  return argsCodec != nullptr ? static_cast<uint32_t>(argsCodec->Args().size()) : 0;
}

bool MessageParser::RegisterCallback(const Callback &callback)
{
  return callbackDispatcher.Register(callback);
}