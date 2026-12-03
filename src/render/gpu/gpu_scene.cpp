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
#include <d2d1.h>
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

    /// @brief Nombre de polygones découpés en triangles, puis écrits, en une fois : leurs triangles tiennent dans le cache du processeur.
    constexpr std::size_t FaceBlock{16384};

    /// @brief Couleur d'un sommet : rouge, vert et bleu, dans l'ordre des octets attendu par la carte graphique, opaque.
    std::uint32_t PackColor(const ecosim::Color color) {
        return static_cast<std::uint32_t>(color.red) | static_cast<std::uint32_t>(color.green) << 8
               | static_cast<std::uint32_t>(color.blue) << 16 | 0xFF000000u;
    }

    /// @brief Couleur Direct2D : rouge, vert, bleu, de 0 à 1, opaque.
    D2D1_COLOR_F ToD2D(const ecosim::Color color) {
        return {color.red / 255.0f, color.green / 255.0f, color.blue / 255.0f, 1.0f};
    }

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
        /// @brief Direct2D : sa fabrique, créée une fois.
        Com<ID2D1Factory> d2dFactory;
        /// @brief Style des traits de la 2D : bouts ronds.
        Com<ID2D1StrokeStyle> d2dStroke;
        /// @brief Surface Direct2D qui dessine dans l'image de la carte graphique ; refaite quand l'image change de taille.
        Com<ID2D1RenderTarget> d2dTarget;
        /// @brief Pinceau de couleur unie de cette surface.
        Com<ID2D1SolidColorBrush> d2dBrush;
        /// @brief Fond de la 2D, que la carte graphique recopie avant de dessiner les animaux dessus.
        Com<ID3D11Texture2D> background;
        /// @brief Version du fond (GroundCache::Version) ; 0 sans fond.
        std::uint64_t backgroundVersion{0};
        /// @brief Largeur du fond, en pixels.
        int backgroundWidth{0};
        /// @brief Hauteur du fond, en pixels.
        int backgroundHeight{0};
        /// @brief Triangles du bloc de polygones en cours de découpe ; gardé d'une image à l'autre pour ne pas réserver de mémoire à chaque image.
        std::vector<ecosim::FaceTriangles> triangles;
        /// @brief Rang du premier sommet de chaque polygone du paquet en cours d'écriture, dans le lot ouvert, à partir de son début.
        std::vector<UINT> starts;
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
            if (FAILED(D3D11CreateDevice(adapter.Get(), driver, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels,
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
            d2dBrush.Reset();
            d2dTarget.Reset();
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

        /// @brief Prépare Direct2D sur l'image de la carte graphique : fabrique, style des traits, surface et pinceau.
        /// @return Vrai si tout est prêt.
        bool EnsureDirect2D() {
            if (!d2dFactory) {
                if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr,
                                             reinterpret_cast<void**>(d2dFactory.Put())))) {
                    return false;
                }
                const D2D1_STROKE_STYLE_PROPERTIES round{D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                         D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_SOLID, 0.0f};
                if (FAILED(d2dFactory->CreateStrokeStyle(round, nullptr, 0, d2dStroke.Put()))) return false;
            }
            if (d2dTarget) return true;
            Com<IDXGISurface> surface;
            if (FAILED(target->QueryInterface(__uuidof(IDXGISurface), reinterpret_cast<void**>(surface.Put())))) {
                return false;
            }
            // 96 points par pouce : une unité est un pixel.
            const D2D1_RENDER_TARGET_PROPERTIES properties{D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                                           {DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_PREMULTIPLIED},
                                                           96.0f, 96.0f, D2D1_RENDER_TARGET_USAGE_NONE,
                                                           D2D1_FEATURE_LEVEL_DEFAULT};
            return SUCCEEDED(d2dFactory->CreateDxgiSurfaceRenderTarget(surface.Get(), &properties, d2dTarget.Put()))
                && SUCCEEDED(d2dTarget->CreateSolidColorBrush(D2D1_COLOR_F{0.0f, 0.0f, 0.0f, 1.0f}, d2dBrush.Put()));
        }

        /// @brief Envoie à la carte graphique les sommets écrits dans la mémoire, et les dessine.
        /// @param count Nombre de sommets écrits.
        void Flush(const UINT count) {
            context->Unmap(vertices.Get(), 0);
            if (count > 0) context->Draw(count, 0);
        }

        /// @brief Règle le dessin pour une image de la taille donnée : images, programmes, mémoire et règles de remplissage.
        /// @return Vrai si tout est prêt.
        bool Prepare(const int newWidth, const int newHeight) {
            if (!Resize(newWidth, newHeight)) return false;
            const float size[4]{static_cast<float>(newWidth), static_cast<float>(newHeight), 0.0f, 0.0f};
            context->UpdateSubresource(screen.Get(), 0, nullptr, size, 0, 0);
            ID3D11RenderTargetView* views[]{view.Get()};
            context->OMSetRenderTargets(1, views, nullptr);
            const D3D11_VIEWPORT viewport{0.0f, 0.0f, static_cast<float>(newWidth), static_cast<float>(newHeight), 0.0f, 1.0f};
            context->RSSetViewports(1, &viewport);
            context->RSSetState(rasterizer.Get());
            context->IASetInputLayout(layout.Get());
            context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ID3D11Buffer* buffers[]{vertices.Get()};
            const UINT stride = sizeof(GpuVertex);
            const UINT offset = 0;
            context->IASetVertexBuffers(0, 1, buffers, &stride, &offset);
            context->VSSetShader(vertexShader.Get(), nullptr, 0);
            ID3D11Buffer* constants[]{screen.Get()};
            context->VSSetConstantBuffers(0, 1, constants);
            context->PSSetShader(pixelShader.Get(), nullptr, 0);
            return true;
        }

        /// @brief Ouvre la mémoire des sommets en écriture, en jetant son contenu précédent.
        /// @param out Reçoit l'adresse où écrire.
        /// @return Vrai si la mémoire est ouverte.
        bool Open(GpuVertex*& out) {
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (FAILED(context->Map(vertices.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return false;
            out = static_cast<GpuVertex*>(mapped.pData);
            return true;
        }

        /// @brief Les lots de sommets écrits dans la mémoire de la carte graphique : l'appelant écrit lui-même dans le lot ouvert, puis déclare ce qu'il a écrit.
        struct Writer {
            /// @brief La carte graphique.
            Device& gpu;
            /// @brief Début du lot ouvert.
            GpuVertex* out{nullptr};
            /// @brief Nombre de sommets déjà écrits dans le lot.
            UINT used{0};
            /// @brief Faux dès qu'une ouverture de la mémoire a échoué.
            bool ok{false};

            /// @brief Ouvre le premier lot.
            explicit Writer(Device& gpu) : gpu{gpu}, ok{gpu.Open(out)} {}

            /// @brief Place encore libre dans le lot ouvert, en sommets.
            UINT Room() const { return BatchVertices - used; }

            /// @brief Dessine le lot ouvert, qui est plein, et en ouvre un nouveau.
            /// @return Faux si la mémoire n'a pas pu être ouverte.
            bool Next() {
                gpu.Flush(used);
                used = 0;
                ok = gpu.Open(out);
                return ok;
            }

            /// @brief Dessine le dernier lot.
            void Finish() {
                if (ok) gpu.Flush(used);
            }
        };

        /// @brief Écrit les sommets de tous les polygones dans la mémoire de la carte graphique, par lots, et dessine chaque lot plein.
        /// @param faces Polygones dans l'ordre de dessin.
        /// @param workers Groupe de threads qui découpe les polygones et écrit les sommets ; nul pour tout faire sur le thread appelant.
        /// @return Faux si la mémoire de la carte graphique n'a pas pu être ouverte.
        bool WriteVertices(const std::span<const Face> faces, WorkerPool* workers) {
            // Les sommets sont écrits par lots dans la mémoire de la carte graphique, qui dessine chaque lot.
            // Les polygones sont traités par blocs, dans l'ordre. Dans un bloc, les threads découpent d'abord
            // chaque polygone en triangles ; puis, la place de chacun dans le lot étant calculée, ils écrivent
            // les sommets à leur place : jamais deux threads au même endroit.
            Writer out{*this};
            triangles.resize(FaceBlock);
            starts.resize(FaceBlock);
            for (std::size_t first = 0; first < faces.size() && out.ok; first += FaceBlock) {
                const std::size_t count = std::min(FaceBlock, faces.size() - first);
                RunInPackets(workers, count, [&](const std::size_t from, const std::size_t to) {
                    for (std::size_t i = from; i < to; ++i) triangles[i] = Triangulate(faces[first + i]);
                });
                std::size_t done = 0;
                while (done < count && out.ok) {
                    // Les polygones qui tiennent encore dans le lot ouvert, et leur place dans ce lot.
                    UINT fitted = 0;
                    std::size_t end = done;
                    while (end < count) {
                        const UINT needed = static_cast<UINT>(triangles[end].count * 3);
                        if (fitted + needed > out.Room()) break;
                        starts[end] = fitted;
                        fitted += needed;
                        ++end;
                    }
                    if (end == done) {
                        // Le lot est plein : un polygone tient toujours dans un lot vide.
                        out.Next();
                        continue;
                    }
                    RunInPackets(workers, end - done, [&](const std::size_t from, const std::size_t to) {
                        for (std::size_t k = done + from; k < done + to; ++k) {
                            const Face& face = faces[first + k];
                            const std::uint32_t color = PackColor(face.color);
                            GpuVertex* at = out.out + out.used + starts[k];
                            for (std::size_t t = 0; t < triangles[k].count; ++t) {
                                for (const std::uint8_t corner : triangles[k].corners[t]) {
                                    const ScreenPoint& point = face.points[corner];
                                    *at++ = {static_cast<float>(point.x), static_cast<float>(point.y), color};
                                }
                            }
                        }
                    });
                    out.used += fitted;
                    done = end;
                }
            }
            out.Finish();
            return out.ok;
        }

        /// @brief Lit l'image dessinée par la carte graphique et la copie dans une surface GDI.
        /// @param surface Surface GDI (HDC) qui reçoit l'image.
        /// @param measured Reçoit la durée du dessin puis celle de la copie.
        /// @return Vrai si l'image est copiée.
        bool Present(void* surface, GpuTimings& measured) {
            auto start = std::chrono::steady_clock::now();
            context->CopyResource(staging.Get(), target.Get());
            D3D11_MAPPED_SUBRESOURCE image{};
            // La lecture attend la fin du dessin de la carte graphique.
            if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &image))) return false;
            measured.drawMs = SinceMs(start);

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
            context->Unmap(staging.Get(), 0);
            measured.copyMs = SinceMs(start);
            return true;
        }
    };

    GpuScene::GpuScene(const GpuChoice choice) : device{std::make_unique<Device>()} {
        if (!device->Create(choice)) device.reset();
    }

    GpuScene::~GpuScene() = default;

    bool GpuScene::IsAvailable() const noexcept { return device != nullptr; }

    const GpuTimings& GpuScene::LastTimings() const noexcept { return timings; }

    bool GpuScene::Draw(void* surface, std::span<const Face> faces, const int width, const int height,
                        const Color background, WorkerPool* workers, std::span<const Face> backdrop) {
        if (!device || width <= 0 || height <= 0) return false;
        Device& gpu = *device;
        if (!gpu.Prepare(width, height)) {
            device.reset();
            return false;
        }
        timings = {};
        const auto start = std::chrono::steady_clock::now();
        const float clear[4]{background.red / 255.0f, background.green / 255.0f, background.blue / 255.0f, 1.0f};
        gpu.context->ClearRenderTargetView(gpu.view.Get(), clear);

        // Le décor est petit : un seul thread suffit.
        const bool written = gpu.WriteVertices(backdrop, nullptr) && gpu.WriteVertices(faces, workers);
        timings.fillMs = SinceMs(start);
        if (!written || !gpu.Present(surface, timings)) {
            device.reset();
            return false;
        }
        return true;
    }

    bool GpuScene::HasBackground(const std::uint64_t version, const int width, const int height) const {
        return device && device->background && device->backgroundVersion == version && device->backgroundWidth == width
               && device->backgroundHeight == height;
    }

    bool GpuScene::SetBackground(void* surface, const int width, const int height, const std::uint64_t version) {
        if (!device || width <= 0 || height <= 0) return false;
        Device& gpu = *device;
        const HDC source = static_cast<HDC>(surface);
        const HBITMAP bitmap = static_cast<HBITMAP>(GetCurrentObject(source, OBJ_BITMAP));
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = width;
        // Une hauteur négative : la première ligne est le haut de l'image.
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
        if (GetDIBits(source, bitmap, 0, static_cast<UINT>(height), pixels.data(), &info, DIB_RGB_COLORS) != height) {
            return false;
        }
        // GDI laisse l'opacité à 0 : Direct2D dessine sur un fond opaque.
        for (std::uint32_t& pixel : pixels) pixel |= 0xFF000000u;
        if (!gpu.background || gpu.backgroundWidth != width || gpu.backgroundHeight != height) {
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = static_cast<UINT>(width);
            desc.Height = static_cast<UINT>(height);
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_DEFAULT;
            if (FAILED(gpu.device->CreateTexture2D(&desc, nullptr, gpu.background.Put()))) {
                device.reset();
                return false;
            }
            gpu.backgroundWidth = width;
            gpu.backgroundHeight = height;
        }
        gpu.context->UpdateSubresource(gpu.background.Get(), 0, nullptr, pixels.data(), static_cast<UINT>(width) * 4, 0);
        gpu.backgroundVersion = version;
        return true;
    }

    bool GpuScene::DrawShapes(void* surface, std::span<const FlatShape> shapes, const int width, const int height) {
        if (!device || !device->background || device->backgroundWidth != width || device->backgroundHeight != height) {
            return false;
        }
        Device& gpu = *device;
        if (!gpu.Resize(width, height) || !gpu.EnsureDirect2D()) {
            device.reset();
            return false;
        }
        timings = {};
        const auto start = std::chrono::steady_clock::now();
        // Le fond de la 2D est l'image de départ : les animaux se dessinent par-dessus.
        gpu.context->CopyResource(gpu.target.Get(), gpu.background.Get());
        ID2D1RenderTarget& canvas = *gpu.d2dTarget.Get();
        canvas.BeginDraw();
        for (const FlatShape& shape : shapes) {
            gpu.d2dBrush->SetColor(ToD2D(shape.color));
            // Les pixels entiers désignent le coin de leur pixel : le centre d'un pixel est à +0,5.
            const float x = static_cast<float>(shape.x);
            const float y = static_cast<float>(shape.y);
            switch (shape.kind) {
                case ecosim::ShapeKind::Disc: {
                    const float radius = static_cast<float>(shape.size) + 0.5f;
                    canvas.FillEllipse(D2D1_ELLIPSE{{x + 0.5f, y + 0.5f}, radius, radius}, gpu.d2dBrush.Get());
                    break;
                }
                case ecosim::ShapeKind::Dot: {
                    const float side = static_cast<float>(shape.size);
                    canvas.FillRectangle(D2D1_RECT_F{x, y, x + side, y + side}, gpu.d2dBrush.Get());
                    break;
                }
                case ecosim::ShapeKind::Stroke:
                    canvas.DrawLine(D2D1_POINT_2F{x + 0.5f, y + 0.5f},
                                    D2D1_POINT_2F{static_cast<float>(shape.endX) + 0.5f, static_cast<float>(shape.endY) + 0.5f},
                                    gpu.d2dBrush.Get(), static_cast<float>(shape.size), gpu.d2dStroke.Get());
                    break;
            }
        }
        const HRESULT drawn = canvas.EndDraw();
        timings.fillMs = SinceMs(start);
        if (FAILED(drawn) || !gpu.Present(surface, timings)) {
            device.reset();
            return false;
        }
        return true;
    }
}
