#include <windows.h>
#include <d3d11.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <chrono>
#include <string>

#pragma comment(lib, "d3d11.lib")

const std::string TEST_FILENAME = "test_data.bin";
const size_t FILE_SIZE_MB = 100;
const size_t FILE_SIZE_BYTES = FILE_SIZE_MB * 1024 * 1024;

ID3D11Device* g_pd3dDevice = nullptr;
ID3D11DeviceContext* g_pImmediateContext = nullptr;

class Timer {
    std::chrono::high_resolution_clock::time_point start;
public:
    void Reset() { start = std::chrono::high_resolution_clock::now(); }
    double GetElapsedMillis() {
        auto end = std::chrono::high_resolution_clock::now();
        return std::chrono::duration<double, std::milli>(end - start).count();
    }
};

bool InitDirectX() {
    D3D_FEATURE_LEVEL featureLevel;
    HRESULT hr = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, &g_pd3dDevice, &featureLevel, &g_pImmediateContext
    );
    if (FAILED(hr)) {
        std::cout << "[Ошибка] Не удалось инициализировать DirectX 11. Проверьте драйверы.\n";
        return false;
    }
    return true;
}

void CreateDummyFile() {
    std::cout << "--- Генерация тестового файла (" << FILE_SIZE_MB << " MB) ---\n";
    std::ofstream outFile(TEST_FILENAME, std::ios::binary);
    std::vector<char> buffer(1024 * 1024, 'A'); // 1 MB буфер с буквой 'A'
    
    for (size_t i = 0; i < FILE_SIZE_MB; ++i) {
        outFile.write(buffer.data(), buffer.size());
    }
    outFile.close();
    std::cout << "Файл создан.\n\n";
}

std::vector<char> DiskToRAM() {
    Timer t;
    t.Reset();

    std::ifstream inFile(TEST_FILENAME, std::ios::binary | std::ios::ate);
    if (!inFile) {
        std::cout << "Ошибка открытия файла!\n";
        return {};
    }

    std::streamsize size = inFile.tellg();
    inFile.seekg(0, std::ios::beg);

    std::vector<char> buffer(size);
    if (inFile.read(buffer.data(), size)) {
        double time = t.GetElapsedMillis();
        std::cout << "[DISK -> RAM] Успешно: " << time << " мс (" << (FILE_SIZE_MB / (time / 1000.0)) << " MB/s)\n";
        return buffer;
    }
    return {};
}

ID3D11Buffer* RAMToVRAM(const std::vector<char>& data) {
    if (data.empty()) return nullptr;
    Timer t;
    t.Reset();

    D3D11_BUFFER_DESC bd = {};
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.ByteWidth = static_cast<UINT>(data.size());
    bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    bd.CPUAccessFlags = 0;

    D3D11_SUBRESOURCE_DATA initData = {};
    initData.pSysMem = data.data();

    ID3D11Buffer* pBuffer = nullptr;
    HRESULT hr = g_pd3dDevice->CreateBuffer(&bd, &initData, &pBuffer);

    if (SUCCEEDED(hr)) {
        double time = t.GetElapsedMillis();
        std::cout << "[RAM -> VRAM] Успешно: " << time << " мс (" << (FILE_SIZE_MB / (time / 1000.0)) << " MB/s)\n";
        return pBuffer;
    } else {
        std::cout << "[RAM -> VRAM] Ошибка загрузки в GPU!\n";
        return nullptr;
    }
}

void VRAMToRAM(ID3D11Buffer* pVRAMBuffer, size_t size) {
    if (!pVRAMBuffer) return;
    Timer t;
    t.Reset();

    D3D11_BUFFER_DESC bd = {};
    bd.Usage = D3D11_USAGE_STAGING;
    bd.ByteWidth = static_cast<UINT>(size);
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    
    ID3D11Buffer* pStagingBuffer = nullptr;
    g_pd3dDevice->CreateBuffer(&bd, nullptr, &pStagingBuffer);

    g_pImmediateContext->CopyResource(pStagingBuffer, pVRAMBuffer);

    D3D11_MAPPED_SUBRESOURCE mappedResource;
    if (SUCCEEDED(g_pImmediateContext->Map(pStagingBuffer, 0, D3D11_MAP_READ, 0, &mappedResource))) {
        std::vector<char> backToRam(size);
        memcpy(backToRam.data(), mappedResource.pData, size);
        
        g_pImmediateContext->Unmap(pStagingBuffer, 0);

        double time = t.GetElapsedMillis();
        std::cout << "[VRAM -> RAM] Успешно: " << time << " мс (" << (FILE_SIZE_MB / (time / 1000.0)) << " MB/s)\n";
    }

    if (pStagingBuffer) pStagingBuffer->Release();
}

void RAMToDisk(const std::vector<char>& data) {
    Timer t;
    t.Reset();

    std::ofstream outFile("output_test.bin", std::ios::binary);
    outFile.write(data.data(), data.size());
    outFile.close();

    double time = t.GetElapsedMillis();
    std::cout << "[RAM -> DISK] Успешно: " << time << " мс (" << (FILE_SIZE_MB / (time / 1000.0)) << " MB/s)\n";
}

int main() {
    setlocale(LC_ALL, "Russian");
    
    if (!InitDirectX()) {
        system("pause");
        return 1;
    }

    std::cout << "=== ТЕСТ ПАМЯТИ И СКОРОСТИ ПЕРЕДАЧИ ===\n";
    std::cout << "Внимание: DISK -> VRAM технически проходит через RAM.\n\n";

    CreateDummyFile();
    
    std::cout << "Нажмите Enter для запуска цепочки тестов...\n";
    std::cin.get();

    std::cout << ">>> ЗАПУСК: DISK -> RAM -> VRAM\n";
    
    std::vector<char> ramData = DiskToRAM();
    
    ID3D11Buffer* vramBuffer = nullptr;
    if (!ramData.empty()) {
        vramBuffer = RAMToVRAM(ramData);
    }

    std::cout << "\n>>> ЗАПУСК: ОБРАТНЫЙ ПУТЬ (VRAM -> RAM -> DISK)\n";

    if (vramBuffer) {
        VRAMToRAM(vramBuffer, ramData.size());
        vramBuffer->Release();
    }

    if (!ramData.empty()) {
        RAMToDisk(ramData);
    }

    if (g_pImmediateContext) g_pImmediateContext->Release();
    if (g_pd3dDevice) g_pd3dDevice->Release();

    std::cout << "\nТесты завершены. Файлы созданы, память очищена.\n";
    system("pause");
    return 0;
}