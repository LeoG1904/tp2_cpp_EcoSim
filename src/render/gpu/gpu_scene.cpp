/**
 * @file
 * @brief Direct3D 11 : création de la carte graphique, remplissage des triangles et lecture de l'image.
 */
module;

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>

module ecosim.gpu_scene;

import std;

namespace {
    /// @brief Un sommet envoyé à la carte graphique : un point de l'écran, en pixels, et sa couleur.
    struct GpuVertex {
        /// @brief Abscisse, en pixels.
        float x;
        /// @brief Ordonnée, en pixels.
        float y;
        /// @brief Couleur : rouge, vert, bleu et opacité, un octet chacun, dans cet ordre.
        std::uint32_t color;
    };

    /// @brief Nombre de sommets que la mémoire de la carte graphique reçoit en une fois.
    constexpr UINT BatchVertices{1u << 20};

    /// @brief Nombre maximal de sommets que produit un polygone.
    constexpr UINT MaxFaceVertices{3 * (ecosim::MaxFacePoints - 2)};

    /// @brief Programme de la carte graphique : il place les points en pixels sur l'image et garde leur couleur.
    const std::string ShaderSource{R"(
cbuffer Screen : register(b0) { float2 size; float2 unused; };
struct Input { float2 position : POSITION; float4 color : COLOR; };
struct Output { float4 position : SV_POSITION; float4 color : COLOR; };
Output Vertex(Input input) {
    Output output;
    output.position = float4(input.position.x / size.x * 2.0 - 1.0, 1.0 - input.position.y / size.y * 2.0, 0.0, 1.0);
    output.color = input.color;
    return output;
}
float4 Pixel(Output input) : SV_TARGET { return input.color; }
)"};

    /// @brief Garde un objet COM et le libère à la fin (RAII).
    /// @tparam T Type de l'objet Direct3D.
    template <typename T>
    class Com {
    public:
        Com() = default;
        ~Com() { Reset(); }
        Com(const Com&) = delete;
        Com& operator=(const Com&) = delete;

        /// @brief Libère l'objet gardé.
        void Reset() {
            if (pointer) pointer->Release();
            pointer = nullptr;
        }
        /// @brief Adresse où Direct3D range un nouvel objet ; l'ancien est libéré.
        T** Put() {
            Reset();
            return &pointer;
        }
        /// @brief L'objet gardé.
        T* Get() const { return pointer; }
        /// @brief Accès aux fonctions de l'objet.
        T* operator->() const { return pointer; }
        /// @brief Vrai si un objet est gardé.
        explicit operator bool() const { return pointer != nullptr; }

    private:
        /// @brief L'objet gardé, ou nul.
        T* pointer{nullptr};
    };

    /// @brief Durée écoulée depuis un instant, en millisecondes.
    double SinceMs(const std::chrono::steady_clock::time_point start) {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    }
}

namespace ecosim {
    /// @brief Les objets Direct3D : la carte graphique, ses programmes, sa mémoire et les images.
    struct GpuScene::Device {
        /// @brief La carte graphique.
        Com<ID3D11Device> device;
        /// @brief Ses ordres de dessin.
        Com<ID3D11DeviceContext> context;
        /// @brief Programme appliqué à chaque sommet.
        Com<ID3D11VertexShader> vertexShader;
        /// @brief Programme appliqué à chaque pixel.
        Com<ID3D11PixelShader> pixelShader;
        /// @brief Description d'un sommet.
        Com<ID3D11InputLayout> layout;
        /// @brief Taille de l'image, vue par le programme des sommets.
        Com<ID3D11Buffer> screen;
        /// @brief Mémoire où sont écrits les sommets.
        Com<ID3D11Buffer> vertices;
        /// @brief Règles de remplissage : tous les triangles, quel que soit leur sens.
        Com<ID3D11RasterizerState> rasterizer;
        /// @brief Image dessinée par la carte graphique.
        Com<ID3D11Texture2D> target;
        /// @brief Accès à cette image pour dessiner.
        Com<ID3D11RenderTargetView> view;
        /// @brief Copie de l'image que le processeur peut lire.
        Com<ID3D11Texture2D> staging;
        /// @brief Largeur de l'image, en pixels.
        int width{0};
        /// @brief Hauteur de l'image, en pixels.
        int height{0};

        /// @brief Cherche le processeur graphique matériel qui a le plus de mémoire vidéo.
        /// @param adapter Reçoit l'adaptateur trouvé ; il reste vide si aucun ne convient.
        static void FindDiscrete(Com<IDXGIAdapter1>& adapter) {
            Com<IDXGIFactory1> factory;
            if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(factory.Put())))) return;
            SIZE_T largest = 0;
            Com<IDXGIAdapter1> candidate;
            for (UINT index = 0; factory->EnumAdapters1(index, candidate.Put()) == S_OK; ++index) {
                DXGI_ADAPTER_DESC1 description{};
                candidate->GetDesc1(&description);
                // Le dessin logiciel n'est jamais utilisé : il serait plus lent que GDI.
                if ((description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0 || description.DedicatedVideoMemory <= largest) {
                    continue;
                }
                largest = description.DedicatedVideoMemory;
                adapter.Reset();
                *adapter.Put() = candidate.Get();
                candidate.Get()->AddRef();
            }
        }

        /// @brief Crée la carte graphique, les programmes et la mémoire des sommets.
        /// @param choice Processeur graphique à utiliser.
        /// @return Vrai si tout est prêt.
        bool Create(const GpuChoice choice) {
            const D3D_FEATURE_LEVEL levels[]{D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
            Com<IDXGIAdapter1> adapter;
            if (choice == GpuChoice::Discrete) FindDiscrete(adapter);
            // Seule une vraie carte graphique convient : le dessin logiciel de Direct3D serait plus lent que GDI.
            const D3D_DRIVER_TYPE driver = adapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE;
            if (FAILED(D3D11CreateDevice(adapter.Get(), driver, nullptr, 0, levels,
                                         static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION,
                                         device.Put(), nullptr, context.Put()))) {
                return false;
            }
            Com<ID3DBlob> vertexCode;
            Com<ID3DBlob> pixelCode;
            Com<ID3DBlob> errors;
            if (FAILED(D3DCompile(ShaderSource.data(), ShaderSource.size(), nullptr, nullptr, nullptr, "Vertex",
                                  "vs_4_0", 0, 0, vertexCode.Put(), errors.Put()))
                || FAILED(D3DCompile(ShaderSource.data(), ShaderSource.size(), nullptr, nullptr, nullptr, "Pixel",
                                     "ps_4_0", 0, 0, pixelCode.Put(), errors.Put()))) {
                return false;
            }
            if (FAILED(device->CreateVertexShader(vertexCode->GetBufferPointer(), vertexCode->GetBufferSize(),
                                                  nullptr, vertexShader.Put()))
                || FAILED(device->CreatePixelShader(pixelCode->GetBufferPointer(), pixelCode->GetBufferSize(),
                                                    nullptr, pixelShader.Put()))) {
                return false;
            }
            const D3D11_INPUT_ELEMENT_DESC elements[]{
                {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0}};
            if (FAILED(device->CreateInputLayout(elements, static_cast<UINT>(std::size(elements)),
                                                 vertexCode->GetBufferPointer(), vertexCode->GetBufferSize(),
                                                 layout.Put()))) {
                return false;
            }
            D3D11_BUFFER_DESC screenDesc{};
            screenDesc.ByteWidth = 16;
            screenDesc.Usage = D3D11_USAGE_DEFAULT;
            screenDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            D3D11_BUFFER_DESC vertexDesc{};
            vertexDesc.ByteWidth = BatchVertices * static_cast<UINT>(sizeof(GpuVertex));
            vertexDesc.Usage = D3D11_USAGE_DYNAMIC;
            vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            vertexDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            D3D11_RASTERIZER_DESC rasterDesc{};
            rasterDesc.FillMode = D3D11_FILL_SOLID;
            rasterDesc.CullMode = D3D11_CULL_NONE;
            rasterDesc.DepthClipEnable = TRUE;
            return SUCCEEDED(device->CreateBuffer(&screenDesc, nullptr, screen.Put()))
                && SUCCEEDED(device->CreateBuffer(&vertexDesc, nullptr, vertices.Put()))
                && SUCCEEDED(device->CreateRasterizerState(&rasterDesc, rasterizer.Put()));
        }

        /// @brief Prépare les images de la taille demandée si elles n'ont pas cette taille.
        /// @return Vrai si les images sont prêtes.
        bool Resize(const int newWidth, const int newHeight) {
            if (target && width == newWidth && height == newHeight) return true;
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = static_cast<UINT>(newWidth);
            desc.Height = static_cast<UINT>(newHeight);
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            // Octets dans l'ordre bleu, vert, rouge : c'est celui d'une image Windows.
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_RENDER_TARGET;
            D3D11_TEXTURE2D_DESC readable = desc;
            readable.Usage = D3D11_USAGE_STAGING;
            readable.BindFlags = 0;
            readable.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            if (FAILED(device->CreateTexture2D(&desc, nullptr, target.Put()))
                || FAILED(device->CreateRenderTargetView(target.Get(), nullptr, view.Put()))
                || FAILED(device->CreateTexture2D(&readable, nullptr, staging.Put()))) {
                return false;
            }
            width = newWidth;
            height = newHeight;
            return true;
        }

        /// @brief Envoie à la carte graphique les sommets écrits dans la mémoire, et les dessine.
        /// @param count Nombre de sommets écrits.
        void Flush(const UINT count) {
            context->Unmap(vertices.Get(), 0);
            if (count > 0) context->Draw(count, 0);
        }
    };

    GpuScene::GpuScene(const GpuChoice choice) : device{std::make_unique<Device>()} {
        if (!device->Create(choice)) device.reset();
    }

    GpuScene::~GpuScene() = default;

    bool GpuScene::IsAvailable() const { return device != nullptr; }

    const GpuTimings& GpuScene::LastTimings() const { return timings; }

    bool GpuScene::Draw(void* surface, const std::vector<Face>& faces, const int width, const int height,
                        const Color background) {
        if (!device || width <= 0 || height <= 0) return false;
        Device& gpu = *device;
        if (!gpu.Resize(width, height)) {
            device.reset();
            return false;
        }
        timings = {};
        auto start = std::chrono::steady_clock::now();

        const float size[4]{static_cast<float>(width), static_cast<float>(height), 0.0f, 0.0f};
        gpu.context->UpdateSubresource(gpu.screen.Get(), 0, nullptr, size, 0, 0);
        const float clear[4]{background.red / 255.0f, background.green / 255.0f, background.blue / 255.0f, 1.0f};
        ID3D11RenderTargetView* views[]{gpu.view.Get()};
        gpu.context->OMSetRenderTargets(1, views, nullptr);
        gpu.context->ClearRenderTargetView(gpu.view.Get(), clear);
        const D3D11_VIEWPORT viewport{0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f};
        gpu.context->RSSetViewports(1, &viewport);
        gpu.context->RSSetState(gpu.rasterizer.Get());
        gpu.context->IASetInputLayout(gpu.layout.Get());
        gpu.context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ID3D11Buffer* buffers[]{gpu.vertices.Get()};
        const UINT stride = sizeof(GpuVertex);
        const UINT offset = 0;
        gpu.context->IASetVertexBuffers(0, 1, buffers, &stride, &offset);
        gpu.context->VSSetShader(gpu.vertexShader.Get(), nullptr, 0);
        ID3D11Buffer* constants[]{gpu.screen.Get()};
        gpu.context->VSSetConstantBuffers(0, 1, constants);
        gpu.context->PSSetShader(gpu.pixelShader.Get(), nullptr, 0);

        // Les sommets sont écrits par lots dans la mémoire de la carte graphique, qui dessine chaque lot.
        const auto open = [&gpu](GpuVertex*& out) {
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (FAILED(gpu.context->Map(gpu.vertices.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return false;
            out = static_cast<GpuVertex*>(mapped.pData);
            return true;
        };
        GpuVertex* out = nullptr;
        if (!open(out)) {
            device.reset();
            return false;
        }
        UINT used = 0;
        for (const Face& face : faces) {
            if (used + MaxFaceVertices > BatchVertices) {
                gpu.Flush(used);
                used = 0;
                if (!open(out)) {
                    device.reset();
                    return false;
                }
            }
            const FaceTriangles triangles = Triangulate(face);
            const std::uint32_t color = static_cast<std::uint32_t>(face.color.red)
                                      | static_cast<std::uint32_t>(face.color.green) << 8
                                      | static_cast<std::uint32_t>(face.color.blue) << 16 | 0xFF000000u;
            for (std::size_t t = 0; t < triangles.count; ++t) {
                for (const std::uint8_t corner : triangles.corners[t]) {
                    const ScreenPoint& point = face.points[corner];
                    out[used++] = {static_cast<float>(point.x), static_cast<float>(point.y), color};
                }
            }
        }
        gpu.Flush(used);
        timings.fillMs = SinceMs(start);

        start = std::chrono::steady_clock::now();
        gpu.context->CopyResource(gpu.staging.Get(), gpu.target.Get());
        D3D11_MAPPED_SUBRESOURCE image{};
        // La lecture attend la fin du dessin de la carte graphique.
        if (FAILED(gpu.context->Map(gpu.staging.Get(), 0, D3D11_MAP_READ, 0, &image))) {
            device.reset();
            return false;
        }
        timings.drawMs = SinceMs(start);

        start = std::chrono::steady_clock::now();
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        // Les lignes d'une image de la carte graphique peuvent être plus longues que l'image.
        info.bmiHeader.biWidth = static_cast<LONG>(image.RowPitch / 4);
        // Une hauteur négative : la première ligne est le haut de l'image.
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        SetDIBitsToDevice(static_cast<HDC>(surface), 0, 0, static_cast<DWORD>(width), static_cast<DWORD>(height), 0, 0,
                          0, static_cast<UINT>(height), image.pData, &info, DIB_RGB_COLORS);
        gpu.context->Unmap(gpu.staging.Get(), 0);
        timings.copyMs = SinceMs(start);
        return true;
    }
}
