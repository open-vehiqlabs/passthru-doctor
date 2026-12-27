set(fake_variants not-connected in-use failed crash hang exit volts zero unrounded vbatt-unsupported version-failed api-0202 close-failed
	strange-strings init-fails noisy crash-unload runtime-load runtime-load-plain)

function(passthrudoctor_fake target definition output)
	add_library(${target} SHARED fake/FakeJ2534.cpp ${definition})
	set_target_properties(${target} PROPERTIES OUTPUT_NAME ${output} RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/fakes")
	target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/src")
	target_link_libraries(${target} PRIVATE passthrudoctor_platform version)
	project_strict(${target})
endfunction()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS fake/Full0404.def)
file(READ fake/Full0404.def full_0404_exports)
string(REPEAT A 4088 long_export_tail)
file(CONFIGURE OUTPUT LongName.def CONTENT "${full_0404_exports}\tPassThru${long_export_tail} = PassThruOpen\n")

passthrudoctor_fake(fake_full_0404 fake/Full0404.def fake-ok)
passthrudoctor_fake(fake_full_0202 fake/Full0202.def fake-0202)
passthrudoctor_fake(fake_partial fake/Partial.def fake-partial)
passthrudoctor_fake(fake_decorated fake/Decorated.def fake-decorated)
passthrudoctor_fake(fake_long_name "${CMAKE_CURRENT_BINARY_DIR}/LongName.def" fake-long-name)
add_library(fake_marker SHARED fake/Marker.cpp fake/Marker.def)
set_target_properties(fake_marker PROPERTIES OUTPUT_NAME marker RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/fakes")
target_include_directories(fake_marker PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(fake_marker PRIVATE passthrudoctor_platform)
project_strict(fake_marker)
add_custom_command(TARGET fake_marker POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:fake_marker>" "$<TARGET_FILE_DIR:fake_marker>/fake-dependency.dll")
foreach(variant IN LISTS fake_variants)
	add_custom_command(TARGET fake_full_0404 POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:fake_full_0404>" "$<TARGET_FILE_DIR:fake_full_0404>/fake-${variant}.dll")
endforeach()

add_executable(passthrudoctor_tests
	ApplicationTests.cpp
	Check.cpp
	CommandTests.cpp
	ConsoleTests.cpp
	DeviceTests.cpp
	FilesTests.cpp
	InventoryTests.cpp
	LibraryTests.cpp
	MachineTests.cpp
	OptionsTests.cpp
	PeTests.cpp
	PlantingTests.cpp
	ProbeFailureTests.cpp
	ProbeTests.cpp
	Processes.cpp
	ProgramTests.cpp
	ProtocolTests.cpp
	Records.cpp
	RegistryTests.cpp
	RelationsTests.cpp
	RenderTests.cpp
	SignatureTests.cpp
	Standard.cpp
	Support.cpp
	TextTests.cpp
	ValuesTests.cpp)
target_link_libraries(passthrudoctor_tests PRIVATE passthrudoctor::passthrudoctor)
project_strict(passthrudoctor_tests)
add_dependencies(passthrudoctor_tests passthru_doctor fake_full_0404 fake_full_0202 fake_partial fake_decorated fake_long_name fake_marker)

set(test_arguments --fakes "${CMAKE_CURRENT_BINARY_DIR}/fakes" --tool "$<TARGET_FILE:passthru_doctor>" --scratch "${CMAKE_CURRENT_BINARY_DIR}/scratch")
if(PASSTHRUDOCTOR_PEER_DIR)
	list(APPEND test_arguments --peer "${PASSTHRUDOCTOR_PEER_DIR}")
endif()
add_test(NAME passthrudoctor_tests COMMAND passthrudoctor_tests ${test_arguments})
