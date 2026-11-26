#include <memory>
#include <string>
#include <utility>

#include <boost/statechart/custom_reaction.hpp>
#include <boost/statechart/event.hpp>
#include <boost/statechart/simple_state.hpp>
#include <boost/statechart/state_machine.hpp>

#include "rclcpp/rclcpp.hpp"

namespace sc = boost::statechart;

namespace hotel_smacc2
{

struct EvStep : sc::event<EvStep> {};

struct RoomContext
{
  explicit RoomContext(rclcpp::Logger log) : logger(std::move(log)) {}

  rclcpp::Logger logger;
  bool has_pillows{true};
  bool has_sheets{true};
  int stain_cleans_needed{2};
  int clean_attempts{0};
  int max_attempts{3};
  std::string season{"winter"};
  bool finished{false};
  bool escalated{false};
};

struct StCheckSupplies;
struct StInspectStains;
struct StCleanStain;
struct StReplaceLinen;
struct StReplaceBlanket;
struct StCompleted;
struct StManualEscalation;

struct SmHotelRoomCleaning : sc::state_machine<SmHotelRoomCleaning, StCheckSupplies>
{
  explicit SmHotelRoomCleaning(RoomContext & ctx) : ctx_(ctx) {}
  RoomContext & ctx_;
};

struct StCheckSupplies : sc::simple_state<StCheckSupplies, SmHotelRoomCleaning>
{
  using reactions = sc::custom_reaction<EvStep>;

  sc::result react(const EvStep &)
  {
    auto & ctx = outermost_context().ctx_;
    RCLCPP_INFO(
      ctx.logger, "[SMACC2::StCheckSupplies] Перевірка: подушки=%s, простирадла=%s",
      ctx.has_pillows ? "є" : "немає", ctx.has_sheets ? "є" : "немає");
    if (ctx.has_pillows && ctx.has_sheets) {
      return transit<StInspectStains>();
    }
    RCLCPP_WARN(ctx.logger, "[SMACC2::StCheckSupplies] Не вистачає комплекту -> ескалація");
    return transit<StManualEscalation>();
  }
};

struct StInspectStains : sc::simple_state<StInspectStains, SmHotelRoomCleaning>
{
  using reactions = sc::custom_reaction<EvStep>;

  sc::result react(const EvStep &)
  {
    auto & ctx = outermost_context().ctx_;
    if (ctx.stain_cleans_needed > 0) {
      RCLCPP_INFO(ctx.logger, "[SMACC2::StInspectStains] Виявлено пляму -> перехід до очищення");
      return transit<StCleanStain>();
    }
    RCLCPP_INFO(ctx.logger, "[SMACC2::StInspectStains] Плям немає -> заміна білизни");
    return transit<StReplaceLinen>();
  }
};

struct StCleanStain : sc::simple_state<StCleanStain, SmHotelRoomCleaning>
{
  using reactions = sc::custom_reaction<EvStep>;

  sc::result react(const EvStep &)
  {
    auto & ctx = outermost_context().ctx_;
    ++ctx.clean_attempts;
    RCLCPP_INFO(
      ctx.logger, "[SMACC2::StCleanStain] Спроба очищення %d/%d...",
      ctx.clean_attempts, ctx.max_attempts);

    if (ctx.clean_attempts >= ctx.stain_cleans_needed) {
      RCLCPP_INFO(ctx.logger, "[SMACC2::StCleanStain] Пляму успішно видалено!");
      return transit<StReplaceLinen>();
    }
    if (ctx.clean_attempts < ctx.max_attempts) {
      RCLCPP_WARN(ctx.logger, "[SMACC2::StCleanStain] Пляма залишилась -> повторна спроба");
      return transit<StCleanStain>();
    }
    RCLCPP_ERROR(
      ctx.logger, "[SMACC2::StCleanStain] Вичерпано %d спроб -> виклик персоналу",
      ctx.max_attempts);
    return transit<StManualEscalation>();
  }
};

struct StReplaceLinen : sc::simple_state<StReplaceLinen, SmHotelRoomCleaning>
{
  using reactions = sc::custom_reaction<EvStep>;

  sc::result react(const EvStep &)
  {
    auto & ctx = outermost_context().ctx_;
    std::string linen = (ctx.season == "winter") ? "фланелева (зимова)" : "бавовняна (літня)";
    RCLCPP_INFO(
      ctx.logger, "[SMACC2::StReplaceLinen] Сезон=%s -> застеляємо білизну: %s",
      ctx.season.c_str(), linen.c_str());
    return transit<StReplaceBlanket>();
  }
};

struct StReplaceBlanket : sc::simple_state<StReplaceBlanket, SmHotelRoomCleaning>
{
  using reactions = sc::custom_reaction<EvStep>;

  sc::result react(const EvStep &)
  {
    auto & ctx = outermost_context().ctx_;
    std::string blanket = (ctx.season == "winter") ? "тепла пухова ковдра" : "легкий літній плед";
    RCLCPP_INFO(
      ctx.logger, "[SMACC2::StReplaceBlanket] Сезон=%s -> встановлено: %s",
      ctx.season.c_str(), blanket.c_str());
    return transit<StCompleted>();
  }
};

struct StCompleted : sc::simple_state<StCompleted, SmHotelRoomCleaning>
{
  using reactions = sc::custom_reaction<EvStep>;

  sc::result react(const EvStep &)
  {
    auto & ctx = outermost_context().ctx_;
    ctx.finished = true;
    RCLCPP_INFO(ctx.logger, "[SMACC2::StCompleted] Прибирання номера успішно завершено!");
    return discard_event();
  }
};

struct StManualEscalation : sc::simple_state<StManualEscalation, SmHotelRoomCleaning>
{
  using reactions = sc::custom_reaction<EvStep>;

  sc::result react(const EvStep &)
  {
    auto & ctx = outermost_context().ctx_;
    ctx.finished = true;
    ctx.escalated = true;
    RCLCPP_WARN(ctx.logger, "[SMACC2::StManualEscalation] Потрібне втручання персоналу готелю.");
    return discard_event();
  }
};

}  // namespace hotel_smacc2

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("hotel_fsm_smacc2");

  hotel_smacc2::RoomContext ctx(node->get_logger());
  ctx.has_pillows = node->declare_parameter<bool>("has_pillows", true);
  ctx.has_sheets = node->declare_parameter<bool>("has_sheets", true);
  ctx.stain_cleans_needed = node->declare_parameter<int>("stain_cleans_needed", 2);
  ctx.season = node->declare_parameter<std::string>("season", "winter");

  RCLCPP_INFO(
    node->get_logger(),
    "Запуск SMACC2/FSM прибирання номера (season=%s, stain_cleans_needed=%d)",
    ctx.season.c_str(), ctx.stain_cleans_needed);

  hotel_smacc2::SmHotelRoomCleaning sm(ctx);
  sm.initiate();

  while (rclcpp::ok() && !ctx.finished) {
    sm.process_event(hotel_smacc2::EvStep());
  }

  rclcpp::shutdown();
  return ctx.escalated ? 1 : 0;
}
