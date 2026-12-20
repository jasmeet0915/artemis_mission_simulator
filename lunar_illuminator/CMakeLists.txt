cmake_minimum_required(VERSION 3.8)
project(lunar_illuminator)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(artemis_mission_interfaces REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(gz-transport13 REQUIRED)
find_package(gz-msgs10 REQUIRED)

# --- simulator-agnostic node ------------------------------------------------
# Subscriptions and ordering only; links nothing from any simulator, which is
# what keeps a second simulator a new SimulatorIlluminator, not a new node.
add_library(illuminator_node
  src/illuminator_node.cpp
  src/simulator_illuminator.cpp)
target_include_directories(illuminator_node PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
ament_target_dependencies(illuminator_node rclcpp artemis_mission_interfaces)

# --- Gazebo-specific layer ---------------------------------------------------
add_library(gz_illuminator
  src/gazebo/gazebo_illuminator.cpp
  src/gazebo/gz_light.cpp)
target_include_directories(gz_illuminator PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
target_link_libraries(gz_illuminator
  illuminator_node
  gz-transport13::core
  gz-msgs10::core)
ament_target_dependencies(gz_illuminator rclcpp artemis_mission_interfaces geometry_msgs)

add_executable(gz_illuminator_node src/gazebo/gz_illuminator_main.cpp)
target_link_libraries(gz_illuminator_node gz_illuminator)
ament_target_dependencies(gz_illuminator_node rclcpp)

install(TARGETS gz_illuminator_node
  DESTINATION lib/${PROJECT_NAME})
install(TARGETS illuminator_node gz_illuminator
  DESTINATION lib)
install(DIRECTORY include/
  DESTINATION include)
install(DIRECTORY launch config
  DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  find_package(ament_cmake_gtest REQUIRED)
  set(ament_cmake_copyright_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()

  ament_add_gtest(test_gz_light test/test_gz_light.cpp)
  target_link_libraries(test_gz_light gz_illuminator)

  ament_add_gtest(test_simulator_illuminator test/test_simulator_illuminator.cpp)
  target_link_libraries(test_simulator_illuminator illuminator_node)

  ament_add_gtest(test_illuminator_node test/test_illuminator_node.cpp)
  target_link_libraries(test_illuminator_node illuminator_node)

  ament_add_gtest(test_gazebo_illuminator test/test_gazebo_illuminator.cpp)
  target_link_libraries(test_gazebo_illuminator gz_illuminator)
endif()

ament_package()
