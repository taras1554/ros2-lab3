cmake_minimum_required(VERSION 3.8)
project(lab3_pkg)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(Boost REQUIRED)
find_package(behaviortree_cpp REQUIRED)

# Завдання 3.1 (варіант 1): Скінченний автомат (SMACC2 / Boost.Statechart)
add_executable(hotel_fsm_smacc2 src/hotel_fsm_smacc2.cpp)
target_link_libraries(hotel_fsm_smacc2 PRIVATE
  rclcpp::rclcpp
  Boost::boost
)

# Завдання 3.1 (варіант 2): Дерево поведінки (BehaviorTree.CPP v4)
add_executable(hotel_bt src/hotel_bt.cpp)
target_link_libraries(hotel_bt PRIVATE
  rclcpp::rclcpp
  behaviortree_cpp::behaviortree_cpp
)

# Завдання 3.2: Симуляція П-регулятора суглоба та компенсація затримок
add_executable(p_controller_sim src/p_controller_sim.cpp)
target_link_libraries(p_controller_sim PRIVATE
  rclcpp::rclcpp
  ${std_msgs_TARGETS}
)

install(TARGETS
  hotel_fsm_smacc2
  hotel_bt
  p_controller_sim
  DESTINATION lib/${PROJECT_NAME}
)

install(DIRECTORY trees urdf config launch scripts
  DESTINATION share/${PROJECT_NAME}
)

ament_package()
