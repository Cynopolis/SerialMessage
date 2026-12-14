/**
 * @file test_messageable.cpp
 * @brief Tests for the Messageable type-erased interface: it must be usable
 * as the container/base type so consumers never name the Message<...>
 * template parameters.
 */
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <memory>
#include <type_traits>
#include <vector>

#include "loopback_message.h"
#include "messageable.h"

namespace {
// A hand-written Messageable implementation that is NOT a Message<...>.
// Consumers must be able to mix it with templated messages in one container.
class HandwrittenMessageable : public Messageable {
public:
  static inline bool destructed = false;
  ~HandwrittenMessageable() override { destructed = true; }

  void Init(uint32_t) override {}
  void PrintArgs() override {}
  void Update() override {}
  bool IsNewData() override { return newData; }
  void ClearNewData() override { newData = false; }
  int32_t *GetArgs() override { return args.data(); }
  uint32_t GetMaxArgs() override { return 4; }
  uint32_t GetPopulatedArgs() override { return 1; }
  bool RegisterCallback(const callback_intf::Callback &) override {
    return true;
  }

  void SetArgs(int32_t value) { args[0] = value; }
  void SetNewData() { newData = true; }

private:
  std::array<int32_t, 4> args{};
  bool newData{false};
};
} // namespace

TEST_CASE("Message is-a Messageable", "[messageable]") {
  STATIC_REQUIRE(std::is_base_of<Messageable, Message<64, 8, 2>>::value);
  STATIC_REQUIRE(std::is_convertible<Message<64, 8, 2> *, Messageable *>::value);
}

TEST_CASE("Messageable works as a container type", "[messageable]") {
  std::vector<std::unique_ptr<Messageable>> messages;
  messages.push_back(
      std::unique_ptr<Messageable>(new LoopbackMessage<64, 8, 2>()));
  messages.push_back(std::unique_ptr<Messageable>(new HandwrittenMessageable()));

  // Virtual dispatch through the base pointer, no template names in sight.
  Messageable *templated = messages[0].get();
  Messageable *handwritten = messages[1].get();

  templated->Init(115200);
  handwritten->Init(0);
  REQUIRE(templated->GetMaxArgs() == 8);
  REQUIRE(handwritten->GetMaxArgs() == 4);
}

TEST_CASE("Full parse and callback flow through a Messageable pointer",
          "[messageable]") {
  static bool callbackFired = false;
  static int32_t seenFirstArg = 0;
  callbackFired = false;
  seenFirstArg = 0;

  std::unique_ptr<Messageable> message(
      new LoopbackMessage<64, 8, 2>());
  REQUIRE(message->RegisterCallback(
      callback_intf::Callback{128, +[](const uint32_t *data, uint32_t) -> bool {
        seenFirstArg = static_cast<int32_t>(data[0]);
        callbackFired = true;
        return true;
      }}));

  static_cast<LoopbackMessage<64, 8, 2> *>(message.get())->Feed("!128,4096;");
  message->Update();

  REQUIRE(callbackFired);
  REQUIRE(seenFirstArg == 128);
  REQUIRE(message->GetPopulatedArgs() == 2);
  REQUIRE_FALSE(message->IsNewData()); // auto-cleared by the callback
}

TEST_CASE("Deleting through a Messageable pointer calls the derived "
          "destructor",
          "[messageable]") {
  HandwrittenMessageable::destructed = false;
  {
    std::unique_ptr<Messageable> message(new HandwrittenMessageable());
    static_cast<HandwrittenMessageable *>(message.get())->SetNewData();
    REQUIRE(message->IsNewData());
  }
  REQUIRE(HandwrittenMessageable::destructed);
}