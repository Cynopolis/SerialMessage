#ifndef MESSAGE_PARSER_H_
#define MESSAGE_PARSER_H_
#include "message-parser.h"
#endif // MESSAGE_PARSER_H_

/**
 * @brief Construct a parser over a byte source
 * @param byteSource the transport to pump
 */
template <uint32_t FRAME_CAPACITY, uint32_t MAX_ARGS, uint32_t MAX_CALLBACKS>
MessageParser<FRAME_CAPACITY, MAX_ARGS, MAX_CALLBACKS>::MessageParser(
    ByteSource &byteSource)
    : byteSource(byteSource) {}

/**
 * @brief Pump the byte source and parse any frame that completed
 * @return what this pump produced
 */
template <uint32_t FRAME_CAPACITY, uint32_t MAX_ARGS, uint32_t MAX_CALLBACKS>
ParseResult MessageParser<FRAME_CAPACITY, MAX_ARGS, MAX_CALLBACKS>::Update() {
  // Pump the byte source through the frame decoder until it drains, decoding
  // and dispatching every complete frame found. A burst of back-to-back
  // frames buffered in the transport is delivered by a single pump; the
  // returned result describes the last frame decoded (GetArgs()/Count()
  // reflect that same frame). Bytes after the last complete frame stay in
  // the source for the next Update().
  ParseResult outcome = ParseResult::NO_DATA;
  while (true) {
    while (!frameDecoder.FrameReady() && byteSource.available()) {
      frameDecoder.ProcessByte(byteSource.read());
    }
    if (!frameDecoder.FrameReady()) {
      break; // source drained without completing another frame
    }

    DecodeStatus status =
        argsCodec.Decode(frameDecoder.FrameData(), frameDecoder.FrameLength());
    frameDecoder.ClearFrame();
    if (status == DecodeStatus::TOO_MANY_ARGS) {
      // Dropped frames report their reason instead of silently truncating
      // (the original code wrote out of bounds here; see the refactor plan).
      outcome = ParseResult::TOO_MANY_ARGS;
      continue;
    }

    ArgsResult result{argsCodec.Args(), argsCodec.Count(),
                      argsCodec.MessageId()};
    callbackDispatcher.Dispatch(result);
    outcome = argsCodec.Count() > 0 ? ParseResult::OK
                                    : ParseResult::EMPTY_PAYLOAD;
  }
  return outcome;
}

/**
 * @brief Return a pointer to the args array of the most recent frame
 * @return a pointer to the args array
 */
template <uint32_t FRAME_CAPACITY, uint32_t MAX_ARGS, uint32_t MAX_CALLBACKS>
int32_t *MessageParser<FRAME_CAPACITY, MAX_ARGS, MAX_CALLBACKS>::GetArgs() {
  return argsCodec.Args();
}

/**
 * @brief Returns the capacity of the args array
 * @return the maximum number of args the parser can hold
 */
template <uint32_t FRAME_CAPACITY, uint32_t MAX_ARGS, uint32_t MAX_CALLBACKS>
uint32_t MessageParser<FRAME_CAPACITY, MAX_ARGS, MAX_CALLBACKS>::GetMaxArgs() {
  return MAX_ARGS;
}

/**
 * @brief Returns the number of args populated by the most recent frame
 * @return the number of args that have been populated for the current message
 */
template <uint32_t FRAME_CAPACITY, uint32_t MAX_ARGS, uint32_t MAX_CALLBACKS>
uint32_t
MessageParser<FRAME_CAPACITY, MAX_ARGS, MAX_CALLBACKS>::GetPopulatedArgs() {
  return argsCodec.Count();
}

/**
 * @brief Register a callback function to be called when new data is received
 * @param callback the callback to register, with the message ID it handles
 * @return true if the callback was registered, false if the callback table
 * is full
 */
template <uint32_t FRAME_CAPACITY, uint32_t MAX_ARGS, uint32_t MAX_CALLBACKS>
bool MessageParser<FRAME_CAPACITY, MAX_ARGS,
                   MAX_CALLBACKS>::RegisterCallback(
    const callback_intf::Callback &callback) {
  return callbackDispatcher.Register(callback);
}