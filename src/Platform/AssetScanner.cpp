#include "AssetScanner.hpp"
#include "Platform/StringEncoding.hpp"

#include <exception>

using namespace jsrf::port;
using namespace Platform;
using namespace Windows::Foundation;
using namespace Windows::Storage;
using namespace Windows::Storage::Streams;

namespace {
constexpr UINT32 kChunkBytes = 64 * 1024;
constexpr UINT64 kMaximumExecutableBytes = 64ull * 1024 * 1024;
constexpr UINT64 kMaximumAssetBytes = 1024ull * 1024 * 1024;
std::vector<std::string> SplitPath(const std::string& path) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (true) {
        const auto end = path.find('/', start);
        parts.push_back(path.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return parts;
}
} // namespace

AssetScanner::AssetScanner() : m_buffer(ref new Buffer(kChunkBytes)) {}

bool AssetScanner::Ready(Windows::Foundation::IAsyncInfo^ operation) {
    if (!operation) throw ref new COMException(E_UNEXPECTED);
    const auto status = operation->Status;
    if (status == Windows::Foundation::AsyncStatus::Started) return false;
    if (status == Windows::Foundation::AsyncStatus::Canceled) throw ref new COMException(E_ABORT);
    return true;
}

void AssetScanner::CloseStream() {
    if (m_stream) {
        delete m_stream;
        m_stream = nullptr;
    }
}

void AssetScanner::Fail(Platform::Exception^ error) {
    Fail("Storage check failed: " + ToUtf8(error->Message));
}

void AssetScanner::Fail(const std::string& message) {
    CloseStream();
    m_phase = Phase::Idle;
    m_report.state = ScanState::Error;
    if (m_report.executable == ExecutableState::Unknown) m_report.executable = ExecutableState::Error;
    if (m_report.manifest == ManifestState::Validating) m_report.manifest = ManifestState::Error;
    m_report.message = message;
}

bool AssetScanner::IsAssetPhase() {
    return m_phase == Phase::ResolveAssetFolder || m_phase == Phase::FindAsset ||
           m_phase == Phase::OpenAsset || m_phase == Phase::ReadAsset;
}

void AssetScanner::Cancel() {
    if (m_report.state != ScanState::Running) return;
    Windows::Foundation::IAsyncInfo^ active = nullptr;
    switch (m_phase) {
        case Phase::CreateFolder: active = m_createOperation; break;
        case Phase::ListRoot: active = m_itemsOperation; break;
        case Phase::FindExecutable:
        case Phase::FindManifest:
        case Phase::FindAsset: active = m_findOperation; break;
        case Phase::OpenExecutable:
        case Phase::OpenManifest:
        case Phase::OpenAsset: active = m_openOperation; break;
        case Phase::ReadExecutable:
        case Phase::ReadManifest:
        case Phase::ReadAsset: active = m_readOperation; break;
        case Phase::ResolveAssetFolder: active = m_folderOperation; break;
        default: break;
    }
    if (active && active->Status == Windows::Foundation::AsyncStatus::Started) active->Cancel();
    CloseStream();
    m_phase = Phase::Idle;
    m_report.state = ScanState::NotStarted;
    m_report.message = "Scan cancelled.";
}

void AssetScanner::Start() {
    Cancel();
    m_hash = Md5{};
    m_assetHash = Sha256{};
    m_report = AssetReport{};
    m_manifestText.clear();
    m_manifest = ManifestParseResult{};
    m_assetIndex = 0;
    m_segments.clear();
    m_segmentIndex = 0;
    m_assetBytes = 0;
    m_currentFolder = nullptr;
    m_folderOperation = nullptr;
    m_report.state = ScanState::Running;
    m_report.message = "Checking LocalState\\Game; game data is not loaded.";
    try {
        m_phase = Phase::CreateFolder;
        m_createOperation = ApplicationData::Current->LocalFolder->CreateFolderAsync(
            "Game", CreationCollisionOption::OpenIfExists);
    } catch (Platform::Exception^ error) { Fail(error); }
}

void AssetScanner::StartManifest() {
    CloseStream();
    m_phase = Phase::FindManifest;
    m_findOperation = m_root->TryGetItemAsync("assets.manifest");
}

void AssetScanner::CompleteScan() {
    CloseStream();
    m_phase = Phase::Idle;
    m_report.state = ScanState::Complete;
    m_report.currentAsset.clear();
    if (m_report.manifest == ManifestState::Validating) {
        const bool allOk = m_report.manifestValidated == m_report.manifestEntries &&
                           m_report.manifestMissing == 0 && m_report.manifestMismatch == 0 &&
                           m_report.manifestErrors == 0;
        m_report.manifest = allOk ? ManifestState::Valid : ManifestState::Partial;
    }
    if (m_report.manifest == ManifestState::NotSupplied) {
        m_report.manifestMessage = "Optional: add assets.manifest to validate listed game files.";
    } else if (m_report.manifest == ManifestState::Valid) {
        m_report.manifestMessage = "Listed assets matched. This does not enable gameplay.";
    } else if (m_report.manifest == ManifestState::Partial) {
        m_report.manifestMessage = "See counts below; missing or mismatched files are not loaded.";
    }
}

void AssetScanner::BeginAsset(std::size_t index) {
    // Skip oversized entries iteratively; a malformed manifest must not recurse.
    while (index < m_manifest.entries.size()) {
        const auto& entry = m_manifest.entries[index];
        if (entry.size > kMaximumAssetBytes) {
            ++m_report.manifestErrors;
            m_report.manifestMessage = "Asset exceeds 1 GiB check limit: " + entry.path;
            ++index;
            continue;
        }
        m_assetIndex = index;
        m_report.currentAsset = entry.path;
        m_report.manifestMessage = "Validating " + entry.path;
        m_assetHash = Sha256{};
        m_assetBytes = 0;
        m_segments = SplitPath(entry.path);
        m_segmentIndex = 0;
        m_currentFolder = m_root;
        m_phase = Phase::ResolveAssetFolder;
        m_folderOperation = nullptr;
        return;
    }
    m_assetIndex = m_manifest.entries.size();
    CompleteScan();
}

void AssetScanner::AdvanceAsset() {
    CloseStream();
    BeginAsset(m_assetIndex + 1);
}

void AssetScanner::FailAsset(const std::string& message) {
    ++m_report.manifestErrors;
    m_report.manifestMessage = message;
    AdvanceAsset();
}

void AssetScanner::Tick() {
    if (m_report.state != ScanState::Running) return;
    try {
        switch (m_phase) {
        case Phase::CreateFolder:
            if (!Ready(m_createOperation)) return;
            m_root = m_createOperation->GetResults();
            m_createOperation = nullptr;
            m_phase = Phase::ListRoot;
            m_itemsOperation = m_root->GetItemsAsync();
            break;
        case Phase::ListRoot:
            if (!Ready(m_itemsOperation)) return;
            m_report.rootItemCount = m_itemsOperation->GetResults()->Size;
            m_itemsOperation = nullptr;
            m_phase = Phase::FindExecutable;
            m_findOperation = m_root->TryGetItemAsync("base.xbe");
            break;
        case Phase::FindExecutable: {
            if (!Ready(m_findOperation)) return;
            auto item = m_findOperation->GetResults();
            m_findOperation = nullptr;
            auto file = dynamic_cast<StorageFile^>(item);
            if (!file) {
                m_report.executable = ExecutableState::Missing;
                m_report.message = "Supply base.xbe from your own US game copy. No game files are bundled.";
                StartManifest();
                break;
            }
            m_phase = Phase::OpenExecutable;
            m_openOperation = file->OpenSequentialReadAsync();
            break;
        }
        case Phase::OpenExecutable:
            if (!Ready(m_openOperation)) return;
            m_stream = m_openOperation->GetResults();
            m_openOperation = nullptr;
            m_phase = Phase::ReadExecutable;
            m_buffer->Length = 0;
            m_readOperation = m_stream->ReadAsync(m_buffer, kChunkBytes, InputStreamOptions::Partial);
            break;
        case Phase::ReadExecutable: {
            if (!Ready(m_readOperation)) return;
            auto chunk = m_readOperation->GetResults();
            m_readOperation = nullptr;
            if (chunk->Length == 0) {
                m_report.observedMd5 = m_hash.Finish();
                m_report.executable = (m_report.observedMd5 == kExpectedExecutableMd5)
                    ? ExecutableState::Match : ExecutableState::Mismatch;
                m_report.message = "Executable identity only. Disc assets are not loaded.";
                StartManifest();
                break;
            }
            if (m_hash.BytesProcessed() + chunk->Length > kMaximumExecutableBytes) {
                m_report.executable = ExecutableState::TooLarge;
                m_report.message = "The identification check accepts at most 64 MiB.";
                StartManifest();
                break;
            }
            std::array<std::uint8_t, kChunkBytes> bytes{};
            auto reader = DataReader::FromBuffer(chunk);
            reader->ReadBytes(Platform::ArrayReference<std::uint8_t>(bytes.data(), chunk->Length));
            m_hash.Update(bytes.data(), chunk->Length);
            m_report.executableBytes = m_hash.BytesProcessed();
            m_buffer->Length = 0;
            m_readOperation = m_stream->ReadAsync(m_buffer, kChunkBytes, InputStreamOptions::Partial);
            break;
        }
        case Phase::FindManifest: {
            if (!Ready(m_findOperation)) return;
            auto item = m_findOperation->GetResults();
            m_findOperation = nullptr;
            auto file = dynamic_cast<StorageFile^>(item);
            if (!file) {
                m_report.manifest = ManifestState::NotSupplied;
                CompleteScan();
                break;
            }
            m_report.manifest = ManifestState::Validating;
            m_phase = Phase::OpenManifest;
            m_openOperation = file->OpenSequentialReadAsync();
            break;
        }
        case Phase::OpenManifest:
            if (!Ready(m_openOperation)) return;
            m_stream = m_openOperation->GetResults();
            m_openOperation = nullptr;
            m_phase = Phase::ReadManifest;
            m_buffer->Length = 0;
            m_readOperation = m_stream->ReadAsync(m_buffer, kChunkBytes, InputStreamOptions::Partial);
            break;
        case Phase::ReadManifest: {
            if (!Ready(m_readOperation)) return;
            auto chunk = m_readOperation->GetResults();
            m_readOperation = nullptr;
            if (chunk->Length == 0) {
                CloseStream();
                m_manifest = ParseAssetManifest(m_manifestText);
                if (!m_manifest.ok) {
                    m_report.manifest = ManifestState::Invalid;
                    m_report.manifestMessage = m_manifest.error;
                    CompleteScan();
                    break;
                }
                m_report.manifestEntries = m_manifest.entries.size();
                m_report.manifest = ManifestState::Validating;
                m_assetIndex = 0;
                BeginAsset(0);
                break;
            }
            if (m_manifestText.size() + chunk->Length > kMaxManifestBytes) {
                CloseStream();
                m_report.manifest = ManifestState::Invalid;
                m_report.manifestMessage = "Manifest exceeds 1 MiB";
                CompleteScan();
                break;
            }
            std::array<std::uint8_t, kChunkBytes> bytes{};
            auto reader = DataReader::FromBuffer(chunk);
            reader->ReadBytes(Platform::ArrayReference<std::uint8_t>(bytes.data(), chunk->Length));
            m_manifestText.append(reinterpret_cast<const char*>(bytes.data()), chunk->Length);
            m_buffer->Length = 0;
            m_readOperation = m_stream->ReadAsync(m_buffer, kChunkBytes, InputStreamOptions::Partial);
            break;
        }
        case Phase::ResolveAssetFolder:
            if (m_segmentIndex + 1 >= m_segments.size()) {
                m_phase = Phase::FindAsset;
                m_findOperation = m_currentFolder->TryGetItemAsync(ToPlatform(m_segments.back()));
                break;
            }
            if (!m_folderOperation) {
                m_folderOperation = m_currentFolder->GetFolderAsync(ToPlatform(m_segments[m_segmentIndex]));
                break;
            }
            if (!Ready(m_folderOperation)) return;
            m_currentFolder = m_folderOperation->GetResults();
            m_folderOperation = nullptr;
            ++m_segmentIndex;
            break;
        case Phase::FindAsset: {
            if (!Ready(m_findOperation)) return;
            auto item = m_findOperation->GetResults();
            m_findOperation = nullptr;
            auto file = dynamic_cast<StorageFile^>(item);
            if (!file) {
                ++m_report.manifestMissing;
                AdvanceAsset();
                break;
            }
            m_phase = Phase::OpenAsset;
            m_openOperation = file->OpenSequentialReadAsync();
            break;
        }
        case Phase::OpenAsset:
            if (!Ready(m_openOperation)) return;
            m_stream = m_openOperation->GetResults();
            m_openOperation = nullptr;
            m_phase = Phase::ReadAsset;
            m_buffer->Length = 0;
            m_readOperation = m_stream->ReadAsync(m_buffer, kChunkBytes, InputStreamOptions::Partial);
            break;
        case Phase::ReadAsset: {
            if (!Ready(m_readOperation)) return;
            auto chunk = m_readOperation->GetResults();
            m_readOperation = nullptr;
            const auto& entry = m_manifest.entries[m_assetIndex];
            if (chunk->Length == 0) {
                const auto digest = m_assetHash.Finish();
                if (m_assetBytes == entry.size && digest == entry.sha256) ++m_report.manifestValidated;
                else ++m_report.manifestMismatch;
                AdvanceAsset();
                break;
            }
            if (m_assetBytes + chunk->Length > kMaximumAssetBytes) {
                FailAsset("Asset exceeds 1 GiB check limit: " + entry.path);
                break;
            }
            std::array<std::uint8_t, kChunkBytes> bytes{};
            auto reader = DataReader::FromBuffer(chunk);
            reader->ReadBytes(Platform::ArrayReference<std::uint8_t>(bytes.data(), chunk->Length));
            m_assetHash.Update(bytes.data(), chunk->Length);
            m_assetBytes += chunk->Length;
            if (m_assetBytes > entry.size) {
                ++m_report.manifestMismatch;
                AdvanceAsset();
                break;
            }
            m_buffer->Length = 0;
            m_readOperation = m_stream->ReadAsync(m_buffer, kChunkBytes, InputStreamOptions::Partial);
            break;
        }
        default: break;
        }
    } catch (Platform::Exception^ error) {
        if (IsAssetPhase()) {
            if (m_phase == Phase::ResolveAssetFolder) {
                ++m_report.manifestMissing;
                AdvanceAsset();
            } else {
                FailAsset("Asset read error: " + ToUtf8(error->Message));
            }
        } else Fail(error);
    } catch (const std::exception& error) {
        if (IsAssetPhase()) FailAsset(std::string("Asset error: ") + error.what());
        else Fail(std::string("Storage error: ") + error.what());
    }
}
