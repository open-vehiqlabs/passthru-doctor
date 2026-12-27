#pragma once

#include "vehiqlabs/passthrudoctor/WindowsTrust.hpp"

namespace vehiqlabs::passthrudoctor {
	FARPROC WINAPI procedureAddress(HMODULE module, LPCSTR name);

	struct Win32Api final {
		decltype(&::RegOpenKeyExW) regOpenKey = &::RegOpenKeyExW;
		decltype(&::RegQueryInfoKeyW) regQueryInfoKey = &::RegQueryInfoKeyW;
		decltype(&::RegEnumKeyExW) regEnumKey = &::RegEnumKeyExW;
		decltype(&::RegEnumValueW) regEnumValue = &::RegEnumValueW;
		decltype(&::RegCloseKey) regCloseKey = &::RegCloseKey;
		decltype(&::CreateFileW) createFile = &::CreateFileW;
		decltype(&::GetFileSizeEx) getFileSize = &::GetFileSizeEx;
		decltype(&::ReadFile) readFile = &::ReadFile;
		decltype(&::WriteFile) writeFile = &::WriteFile;
		decltype(&::CloseHandle) closeHandle = &::CloseHandle;
		decltype(&::ExpandEnvironmentStringsW) expandEnvironment = &::ExpandEnvironmentStringsW;
		decltype(&::GetEnvironmentVariableW) getEnvironmentVariable = &::GetEnvironmentVariableW;
		decltype(&::IsWow64Process2) isWow64Process2 = &::IsWow64Process2;
		decltype(&::GetModuleFileNameW) getModuleFileName = &::GetModuleFileNameW;
		decltype(&::GetSystemWindowsDirectoryW) getWindowsDirectory = &::GetSystemWindowsDirectoryW;
		decltype(&::SetHandleInformation) setHandleInformation = &::SetHandleInformation;
		decltype(&::TerminateProcess) terminateProcess = &::TerminateProcess;
		decltype(&::CreatePipe) createPipe = &::CreatePipe;
		decltype(&::CreateJobObjectW) createJob = &::CreateJobObjectW;
		decltype(&::SetInformationJobObject) setJobInformation = &::SetInformationJobObject;
		decltype(&::InitializeProcThreadAttributeList) initializeAttributes = &::InitializeProcThreadAttributeList;
		decltype(&::UpdateProcThreadAttribute) updateAttribute = &::UpdateProcThreadAttribute;
		decltype(&::DeleteProcThreadAttributeList) deleteAttributes = &::DeleteProcThreadAttributeList;
		decltype(&::CreateProcessW) createProcess = &::CreateProcessW;
		decltype(&::AssignProcessToJobObject) assignToJob = &::AssignProcessToJobObject;
		decltype(&::ResumeThread) resumeThread = &::ResumeThread;
		decltype(&::WaitForSingleObject) wait = &::WaitForSingleObject;
		decltype(&::GetTickCount64) tickCount = &::GetTickCount64;
		decltype(&::PeekNamedPipe) peekPipe = &::PeekNamedPipe;
		decltype(&::GetExitCodeProcess) getExitCode = &::GetExitCodeProcess;
		decltype(&::TerminateJobObject) terminateJob = &::TerminateJobObject;
		decltype(&::WinVerifyTrust) verifyTrust = &::WinVerifyTrust;
		decltype(&::WTHelperProvDataFromStateData) providerData = &::WTHelperProvDataFromStateData;
		decltype(&::WTHelperGetProvSignerFromChain) providerSigner = &::WTHelperGetProvSignerFromChain;
		decltype(&::CertGetNameStringW) certificateName = &::CertGetNameStringW;
		decltype(&::CryptCATAdminAcquireContext2) catalogAcquire = &::CryptCATAdminAcquireContext2;
		decltype(&::CryptCATAdminCalcHashFromFileHandle2) catalogHash = &::CryptCATAdminCalcHashFromFileHandle2;
		decltype(&::CryptCATAdminEnumCatalogFromHash) catalogFind = &::CryptCATAdminEnumCatalogFromHash;
		decltype(&::CryptCATCatalogInfoFromContext) catalogInfo = &::CryptCATCatalogInfoFromContext;
		decltype(&::CryptCATAdminReleaseCatalogContext) catalogReleaseInfo = &::CryptCATAdminReleaseCatalogContext;
		decltype(&::CryptCATAdminReleaseContext) catalogRelease = &::CryptCATAdminReleaseContext;
		decltype(&::GetStdHandle) getStdHandle = &::GetStdHandle;
		decltype(&::SetDefaultDllDirectories) setDefaultDllDirectories = &::SetDefaultDllDirectories;
		decltype(&::AddDllDirectory) addDllDirectory = &::AddDllDirectory;
		decltype(&::SetErrorMode) setErrorMode = &::SetErrorMode;
		decltype(&::LoadLibraryExW) loadLibrary = &::LoadLibraryExW;
		decltype(&::GetProcAddress) getProcAddress = &procedureAddress;
		decltype(&::GetConsoleMode) getConsoleMode = &::GetConsoleMode;
		decltype(&::WriteConsoleW) writeConsole = &::WriteConsoleW;
	};

	[[nodiscard]] const Win32Api& systemApi();
}
