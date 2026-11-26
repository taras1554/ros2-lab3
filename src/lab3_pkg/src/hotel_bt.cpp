#include <memory>
#include <string>

#include "behaviortree_cpp/bt_factory.h"
#include "rclcpp/rclcpp.hpp"

struct SharedRoomState
{
  rclcpp::Logger logger;
  int stain_cleans_needed{2};
  int attempts_done{0};
};

class CheckPillowsAndSheets : public BT::ConditionNode
{
public:
  CheckPillowsAndSheets(
    const std::string & name, const BT::NodeConfig & config, SharedRoomState * state)
  : BT::ConditionNode(name, config), state_(state) {}

  static BT::PortsList providedPorts()
  {
    return {
      BT::InputPort<bool>("has_pillows"),
      BT::InputPort<bool>("has_sheets")
    };
  }

  BT::NodeStatus tick() override
  {
    bool pillows = getInput<bool>("has_pillows").value_or(false);
    bool sheets = getInput<bool>("has_sheets").value_or(false);
    RCLCPP_INFO(
      state_->logger, "[BT::CheckSupplies] подушки=%s, простирадла=%s",
      pillows ? "є" : "немає", sheets ? "є" : "немає");
    return (pillows && sheets) ? BT::NodeStatus::SUCCESS : BT::NodeStatus::FAILURE;
  }

private:
  SharedRoomState * state_;
};

class IsBedClean : public BT::ConditionNode
{
public:
  IsBedClean(const std::string & name, const BT::NodeConfig & config, SharedRoomState * state)
  : BT::ConditionNode(name, config), state_(state) {}

  static BT::PortsList providedPorts() { return {}; }

  BT::NodeStatus tick() override
  {
    bool clean = (state_->stain_cleans_needed <= 0);
    RCLCPP_INFO(
      state_->logger, "[BT::IsBedClean] Стан ліжка: %s",
      clean ? "чисте (SUCCESS)" : "виявлено пляму (FAILURE)");
    return clean ? BT::NodeStatus::SUCCESS : BT::NodeStatus::FAILURE;
  }

private:
  SharedRoomState * state_;
};

class CleanStain : public BT::SyncActionNode
{
public:
  CleanStain(const std::string & name, const BT::NodeConfig & config, SharedRoomState * state)
  : BT::SyncActionNode(name, config), state_(state) {}

  static BT::PortsList providedPorts() { return {}; }

  BT::NodeStatus tick() override
  {
    ++state_->attempts_done;
    RCLCPP_INFO(state_->logger, "[BT::CleanStain] Спроба очищення #%d", state_->attempts_done);
    if (state_->attempts_done >= state_->stain_cleans_needed) {
      RCLCPP_INFO(state_->logger, "[BT::CleanStain] Пляму видалено (SUCCESS)");
      return BT::NodeStatus::SUCCESS;
    }
    RCLCPP_WARN(state_->logger, "[BT::CleanStain] Пляма залишилась (FAILURE)");
    return BT::NodeStatus::FAILURE;
  }

private:
  SharedRoomState * state_;
};

class ReplaceLinen : public BT::SyncActionNode
{
public:
  ReplaceLinen(const std::string & name, const BT::NodeConfig & config, SharedRoomState * state)
  : BT::SyncActionNode(name, config), state_(state) {}

  static BT::PortsList providedPorts() { return {BT::InputPort<std::string>("season")}; }

  BT::NodeStatus tick() override
  {
    std::string season = getInput<std::string>("season").value_or("summer");
    std::string linen = (season == "winter") ? "фланелева (зимова)" : "бавовняна (літня)";
    RCLCPP_INFO(
      state_->logger, "[BT::ReplaceLinen] Сезон=%s -> заміна білизни: %s",
      season.c_str(), linen.c_str());
    return BT::NodeStatus::SUCCESS;
  }

private:
  SharedRoomState * state_;
};

class ReplaceBlanket : public BT::SyncActionNode
{
public:
  ReplaceBlanket(const std::string & name, const BT::NodeConfig & config, SharedRoomState * state)
  : BT::SyncActionNode(name, config), state_(state) {}

  static BT::PortsList providedPorts() { return {BT::InputPort<std::string>("season")}; }

  BT::NodeStatus tick() override
  {
    std::string season = getInput<std::string>("season").value_or("summer");
    std::string blanket = (season == "winter") ? "тепла пухова ковдра" : "легкий літній плед";
    RCLCPP_INFO(
      state_->logger, "[BT::ReplaceBlanket] Сезон=%s -> встановлено: %s",
      season.c_str(), blanket.c_str());
    return BT::NodeStatus::SUCCESS;
  }

private:
  SharedRoomState * state_;
};

class NotifyStaff : public BT::SyncActionNode
{
public:
  NotifyStaff(const std::string & name, const BT::NodeConfig & config, SharedRoomState * state)
  : BT::SyncActionNode(name, config), state_(state) {}

  static BT::PortsList providedPorts() { return {}; }

  BT::NodeStatus tick() override
  {
    RCLCPP_WARN(
      state_->logger, "[BT::NotifyStaff] Не вдалося виконати автоматично -> сповіщено персонал!");
    return BT::NodeStatus::SUCCESS;
  }

private:
  SharedRoomState * state_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("hotel_bt_node");

  bool has_pillows = node->declare_parameter<bool>("has_pillows", true);
  bool has_sheets = node->declare_parameter<bool>("has_sheets", true);
  int stain_cleans_needed = node->declare_parameter<int>("stain_cleans_needed", 2);
  std::string season = node->declare_parameter<std::string>("season", "winter");

  SharedRoomState state{node->get_logger(), stain_cleans_needed, 0};

  BT::BehaviorTreeFactory factory;
  factory.registerNodeType<CheckPillowsAndSheets>("CheckPillowsAndSheets", &state);
  factory.registerNodeType<IsBedClean>("IsBedClean", &state);
  factory.registerNodeType<CleanStain>("CleanStain", &state);
  factory.registerNodeType<ReplaceLinen>("ReplaceLinen", &state);
  factory.registerNodeType<ReplaceBlanket>("ReplaceBlanket", &state);
  factory.registerNodeType<NotifyStaff>("NotifyStaff", &state);

  static const char * xml_text = R"(
<root BTCPP_format="4" main_tree_to_execute="HotelRoomCleaning">
  <BehaviorTree ID="HotelRoomCleaning">
    <Fallback name="MissionWithFallback">
      <Sequence name="CleaningPipeline">
        <CheckPillowsAndSheets name="CheckSupplies"
                               has_pillows="{has_pillows}"
                               has_sheets="{has_sheets}" />
        <Fallback name="EnsureBedClean">
          <IsBedClean name="CheckStains" />
          <RetryUntilSuccessful num_attempts="3" name="RetryCleanStain">
            <CleanStain name="CleanBedStain" />
          </RetryUntilSuccessful>
        </Fallback>
        <ReplaceLinen name="ChangeLinen" season="{season}" />
        <ReplaceBlanket name="ChangeBlanket" season="{season}" />
      </Sequence>
      <NotifyStaff name="EscalateToStaff" />
    </Fallback>
  </BehaviorTree>
</root>
)";

  auto blackboard = BT::Blackboard::create();
  blackboard->set("has_pillows", has_pillows);
  blackboard->set("has_sheets", has_sheets);
  blackboard->set("season", season);

  auto tree = factory.createTreeFromText(xml_text, blackboard);
  RCLCPP_INFO(
    node->get_logger(),
    "Запуск BehaviorTree.CPP (season=%s, stain_cleans_needed=%d)",
    season.c_str(), stain_cleans_needed);

  BT::NodeStatus status = tree.tickWhileRunning();
  RCLCPP_INFO(
    node->get_logger(), "Фінальний статус дерева: %s", BT::toStr(status).c_str());

  rclcpp::shutdown();
  return 0;
}
