set(generated "${PROJECT_BINARY_DIR}/generated")
configure_file(Version.hpp.in "${generated}/vehiqlabs/passthrudoctor/Version.hpp" @ONLY)

add_library(passthrudoctor STATIC
	Application.cpp
	Command.cpp
	Console.cpp
	Device.cpp
	Files.cpp
	Inventory.cpp
	JsonWriter.cpp
	Library.cpp
	Machine.cpp
	Names.cpp
	Options.cpp
	PeImage.cpp
	Program.cpp
	Relations.cpp
	RenderJson.cpp
	RenderText.cpp
	Signature.cpp
	Text.cpp
	Values.cpp
	Win32Api.cpp
	WinRegistry.cpp
	j2534/J2534.cpp
	probe/Child.cpp
	probe/Protocol.cpp
	probe/WinProber.cpp)
add_library(passthrudoctor::passthrudoctor ALIAS passthrudoctor)
target_include_directories(passthrudoctor PUBLIC "${PROJECT_SOURCE_DIR}/src" "${generated}")
target_link_libraries(passthrudoctor PUBLIC passthrudoctor_hardening wintrust crypt32 advapi32)
project_strict(passthrudoctor)
