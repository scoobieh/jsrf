#pragma once

#include "Core/PortModel.hpp"
#include "Core/Md5.hpp"
#include "Core/Sha256.hpp"
#include "Core/AssetManifest.hpp"
#include "Platform/WinRT.hpp"
#include <array>
#include <string>
#include <vector>

// Non-public WinRT wrapper. All methods and callbacks run on the view's UI thread.
// Polling completed async operations avoids blocking the renderer or capturing
// a raw App pointer in a continuation that could outlive the view.
ref class AssetScanner sealed {
internal:
    AssetScanner();
    void Start();
    void Tick();
    void Cancel();
    const jsrf::port::AssetReport& Report() { return m_report; }
    Platform::String^ Path() { return m_root ? m_root->Path : ref new Platform::String(L"LocalState\\Game"); }
private:
    enum class Phase {
        Idle, CreateFolder, ListRoot, FindExecutable, OpenExecutable, ReadExecutable,
        FindManifest, OpenManifest, ReadManifest,
        ResolveAssetFolder, FindAsset, OpenAsset, ReadAsset
    };
    bool Ready(Windows::Foundation::IAsyncInfo^ operation);
    void CloseStream();
    void Fail(Platform::Exception^ error);
    void Fail(const std::string& message);
    void StartManifest();
    void BeginAsset(std::size_t index);
    void AdvanceAsset();
    void CompleteScan();
    void FailAsset(const std::string& message);
    bool IsAssetPhase();

    Phase m_phase = Phase::Idle;
    Windows::Storage::StorageFolder^ m_root;
    Windows::Foundation::IAsyncOperation<Windows::Storage::StorageFolder^>^ m_createOperation;
    Windows::Foundation::IAsyncOperation<Windows::Foundation::Collections::IVectorView<Windows::Storage::IStorageItem^>^>^ m_itemsOperation;
    Windows::Foundation::IAsyncOperation<Windows::Storage::StorageFolder^>^ m_folderOperation;
    Windows::Foundation::IAsyncOperation<Windows::Storage::IStorageItem^>^ m_findOperation;
    Windows::Foundation::IAsyncOperation<Windows::Storage::Streams::IInputStream^>^ m_openOperation;
    Windows::Foundation::IAsyncOperationWithProgress<Windows::Storage::Streams::IBuffer^, unsigned int>^ m_readOperation;
    Windows::Storage::StorageFolder^ m_currentFolder;
    Windows::Storage::Streams::IInputStream^ m_stream;
    Windows::Storage::Streams::Buffer^ m_buffer;
    jsrf::port::Md5 m_hash;
    jsrf::port::Sha256 m_assetHash;
    jsrf::port::AssetReport m_report;
    std::string m_manifestText;
    jsrf::port::ManifestParseResult m_manifest;
    std::size_t m_assetIndex = 0;
    std::vector<std::string> m_segments;
    std::size_t m_segmentIndex = 0;
    std::uint64_t m_assetBytes = 0;
};
