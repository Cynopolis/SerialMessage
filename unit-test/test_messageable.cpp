/**
 * @file test_messageable.cpp
 * @brief Tests for the Messageable type-erased interface: it must be usable
 * as the container/base type so consumers never name the Message<...>
 * template parameters.
 *
 * The heap is banned project-wide (STANDARDS.md), so these tests exercise
 * polymorphism through stack-allocated objects and base pointers/references;
 * the safety of deleting through a Messageable pointer is guaranteed by a
 * compile-time assertion instead of a runtime test.
 */
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <type_traits>

#include "loopback_message.h"
#include "messageable.h"

namespace {
/**
 * @brief A hand-written Messageable implementation that is NOT a Message<...>.
 * Consumers must be able to mix it with templated messages.
 */
class HandwrittenMessageable : public Messageable {
public:
  /**
   * @brief Initialize the Message object (no-op)
   * @param baudRate ignored
   */
  void Init(uint32_t) override {}
  /** @brief Prints the args array (not needed by tests) */
  void PrintArgs() override {}
  /** @brief Update the Message object (not needed by tests) */
  void Update() override {}
  /**
   * @brief Returns true if there is new data available
   * @return true if SetNewData() has been called and not yet cleared
   */
  bool IsNewData() override { return newData; }
  /** @brief Clears the new data flag */
  void ClearNewData() override { newData = false; }
  /**
   * @brief Return a pointer to the args array
   * @return a pointer to the args array
   */
  int32_t *GetArgs() override { return args.data(); }
  /**
   * @brief Returns the number of args that have been populated
   * @return the fixed capacity of this fake (4)
   */
  uint32_t GetMaxArgs() override { return 4; }
  /**
   * @brief Returns the number of args that have been populated
   * @return always 1 for this fake
   */
  uint32_t GetPopulatedArgs() override { return 1; }
  /**
   * @brief Register a callback function (always succeeds for this fake)
   * @param callback ignored
   * @return true always
   */
  bool RegisterCallback(const callback_intf::Callback &) override {
    return true;
  }

  /**
   * @brief Set the single argument this fake reports
   * @param value the argument value
   */
  void SetArgs(int32_t value) { args[0] = value; }
  /** @brief Mark new data as available. */
  void SetNewData() { newData = true; }

private:
  /** @brief Storage for the single reported argument. */
  std::array<int32_t, 4> args{};
  /** @brief True once SetNewData() has been called and not cleared. */
  bool newData{false};
};
} // namespace

TEST_CASE("Message is-a Messageable", "[messageable]") {
  STATIC_REQUIRE(std::is_base_of<Messageable, Message<64, 8, 2>>::value);
  STATIC_REQUIRE(std::is_convertible<Message<64, 8, 2> *, Messageable *>::value);
}

// Consumers hold Messageable pointers to polymorphic objects, so deleting
// through the base must be well-defined. Checked at compile time because
// exercising it at runtime would require the banned heap.
TEST_CASE("Messageable has a virtual destructor", "[messageable]") {
  STATIC_REQUIRE(std::has_virtual_destructor<Messageable>::value);
}

TEST_CASE("Messageable works as a container type", "[messageable]") {
  LoopbackMessage<64, 8, 2> templated;
  HandwrittenMessageable handwritten;

  // Stack-allocated container of base pointers: no template parameters, no
  // heap.
  Messageable *messages[] = {&templated, &handwritten};

  // Virtual dispatch through the base pointers.
  messages[0]->Init(115200);
  messages[1]->Init(0);
  REQUIRE(messages[0]->GetMaxArgs() == 8);
  REQUIRE(messages[1]->GetMaxArgs() == 4);
}

TEST_CASE("Full parse and callback flow through a Messageable reference",
          "[messageable]") {
  static bool callbackFired = false;
  static int32_t seenFirstArg = 0;
  callbackFired = false;
  seenFirstArg = 0;

  LoopbackMessage<64, 8, 2> implementation;
  Messageable &message = implementation;

  REQUIRE(message.RegisterCallback(
      callback_intf::Callback{128, +[](const uint32_t *data, uint32_t) -> bool {
        seenFirstArg = static_cast<int32_t>(data[0]);
        callbackFired = true;
        return true;
      }}));

  implementation.Feed("!128,4096;");
  message.Update();

  REQUIRE(callbackFired);
  REQUIRE(seenFirstArg == 128);
  REQUIRE(message.GetPopulatedArgs() == 2);
  REQUIRE_FALSE(message.IsNewData()); // auto-cleared by the callback
}