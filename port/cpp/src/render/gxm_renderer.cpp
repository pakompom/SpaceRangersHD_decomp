#include <srhd/render/gxm_renderer.hpp>

#include <psp2/display.h>
#include <psp2/gxm.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace srhd::render {
namespace {

constexpr std::uint32_t kWidth = 960;
constexpr std::uint32_t kHeight = 544;
constexpr unsigned int kBufferCount = 3;
constexpr std::size_t kGpuTimingRecords = 16;
constexpr unsigned int kGpuPollIntervalUs = 100;
constexpr std::size_t kCdramAlign = 0x40000;
constexpr std::size_t kUserAlign = 0x1000;
constexpr std::size_t kFramebufferAlign = 0x100000;
constexpr std::size_t kFramebufferBytes =
    static_cast<std::size_t>(kWidth) * kHeight * 4;
constexpr std::size_t kTexelAlign = 8;
constexpr std::size_t kTextureAlign = 256;
constexpr std::size_t kPatcherBytes = 0x10000;
constexpr std::size_t kUsseBytes = 0x10000;
constexpr std::size_t kBlockBytes = 4096;

constexpr float kClearPositions[6] = {-1.0f, -1.0f, 3.0f, -1.0f, -1.0f, 3.0f};
constexpr std::uint16_t kClearIndices[3] = {0, 1, 2};
constexpr std::uint16_t kQuadIndices[6] = {0, 1, 2, 0, 2, 3};

constexpr std::size_t kClearIndexOffset = sizeof kClearPositions;
constexpr std::size_t kQuadIndexOffset = 4 * 4 * sizeof(float);
constexpr std::size_t kQuadBytes = kQuadIndexOffset + sizeof kQuadIndices;
constexpr std::size_t kQuadsPerBlock = kBlockBytes / kQuadBytes;

std::size_t align_up(std::size_t value, std::size_t alignment) {
  return (value + alignment - 1) / alignment * alignment;
}

std::string sce_code(int rc) {
  char text[16];
  std::snprintf(text, sizeof text, "0x%08X", static_cast<unsigned int>(rc));
  return text;
}

[[noreturn]] void fail(const std::string& step, const std::string& reason) {
  throw std::runtime_error("srhd::render::GxmRenderer: " + step + ": " +
                           reason);
}

[[noreturn]] void fail_sce(const std::string& step, int rc) {
  fail(step, "SCE error " + sce_code(rc));
}

void check(const char* step, int rc) {
  if (rc < 0) {
    fail_sce(step, rc);
  }
}

// Vita's default libstdc++ link leaves the pthread mutex hooks unresolved.
class GpuTimingMutex {
 public:
  GpuTimingMutex() {
    check("sceKernelCreateLwMutex",
          sceKernelCreateLwMutex(&work_, "srhd_gpu_time", 0, 0, nullptr));
  }
  ~GpuTimingMutex() { sceKernelDeleteLwMutex(&work_); }

  void lock() noexcept {
    if (sceKernelLockLwMutex(&work_, 1, nullptr) < 0) {
      std::terminate();
    }
  }
  void unlock() noexcept {
    if (sceKernelUnlockLwMutex(&work_, 1) < 0) {
      std::terminate();
    }
  }

 private:
  SceKernelLwMutexWork work_{};
};

struct DisplayData {
  void* address = nullptr;
};

void display_callback(const void* data) {
  const DisplayData* display = static_cast<const DisplayData*>(data);
  SceDisplayFrameBuf frame{};
  frame.size = sizeof frame;
  frame.base = display->address;
  frame.pitch = kWidth;
  frame.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
  frame.width = kWidth;
  frame.height = kHeight;
  sceDisplaySetFrameBuf(&frame, SCE_DISPLAY_SETBUF_NEXTFRAME);
  sceDisplayWaitVblankStart();
}

void* patcher_alloc(void*, SceSize size) { return std::malloc(size); }

void patcher_free(void*, void* memory) { std::free(memory); }

} // namespace

struct GxmRenderer::Impl {
  enum class MapKind { kNone, kGpu, kVertexUsse, kFragmentUsse };

  struct Block {
    SceUID uid = -1;
    void* base = nullptr;
    std::size_t bytes = 0;
    MapKind map = MapKind::kNone;
  };

  struct Program {
    SceGxmShaderPatcherId id = 0;
    const SceGxmProgram* program = nullptr;
    void* data = nullptr;
  };

  struct Texture {
    SceGxmTexture descriptor{};
    void* data = nullptr;
    std::size_t stride = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
  };

  struct GpuTiming {
    std::uint32_t id = 0;
    unsigned int buffer = 0;
    std::uint64_t submitted_us = 0;
    std::uint32_t elapsed_us = 0;
    GpuTimeStatus status = GpuTimeStatus::lost;
  };

  GxmConfig config;
  bool gxm_initialized = false;
  bool initialized = false;
  bool frame_open = false;
  SceGxmContext* context = nullptr;
  SceGxmShaderPatcher* patcher = nullptr;
  SceGxmRenderTarget* target = nullptr;
  SceGxmColorSurface color[kBufferCount]{};
  SceGxmDepthStencilSurface depth{};
  SceGxmSyncObject* sync[kBufferCount]{};
  void* framebuffer[kBufferCount]{};
  DisplayData display[kBufferCount]{};
  unsigned int front = 0;
  unsigned int back = 0;
  volatile unsigned int* gpu_notifications = nullptr;
  std::uint32_t buffer_frame[kBufferCount]{};
  std::uint32_t observed_frame[kBufferCount]{};
  SceUID gpu_poller = -1;
  std::atomic<bool> stop_gpu_poller{false};
  GpuTimingMutex gpu_timing_mutex;
  GpuTiming gpu_timing[kGpuTimingRecords]{};
  std::uint32_t submitted_frame = 0;
  std::uint32_t last_timed_frame = 0;
  std::uint32_t last_gpu_us = 0;
  void* host_mem = nullptr;
  std::vector<Block> blocks;
  Program sprite_v;
  Program sprite_f;
  Program clear_v;
  Program clear_f;
  SceGxmVertexProgram* sprite_vertex = nullptr;
  SceGxmFragmentProgram* sprite_fragment = nullptr;
  SceGxmVertexProgram* clear_vertex = nullptr;
  SceGxmFragmentProgram* clear_fragment = nullptr;
  const SceGxmProgramParameter* screen_parameter = nullptr;
  void* clear_block = nullptr;
  std::vector<void*> quad_blocks[kBufferCount];
  std::size_t quad_count = 0;
  std::unordered_map<slice::TextureHandle, Texture> textures;
  slice::TextureHandle next_handle = 1;

  void observe_gpu_completions() {
    for (unsigned int buffer = 0; buffer < kBufferCount; ++buffer) {
      const std::uint32_t id = gpu_notifications[buffer];
      if (id == observed_frame[buffer]) {
        continue;
      }
      const std::uint64_t completed_us = sceKernelGetProcessTimeWide();
      observed_frame[buffer] = id;
      std::lock_guard lock(gpu_timing_mutex);
      for (GpuTiming& sample : gpu_timing) {
        if (sample.buffer == buffer && sample.status == GpuTimeStatus::pending &&
            static_cast<std::int32_t>(id - sample.id) > 0) {
          sample.status = GpuTimeStatus::lost;
        }
      }
      GpuTiming& sample = gpu_timing[id % kGpuTimingRecords];
      if (sample.id == id && sample.status == GpuTimeStatus::pending) {
        const auto elapsed_us = completed_us - sample.submitted_us;
        sample.elapsed_us = static_cast<std::uint32_t>(std::min<std::uint64_t>(
            elapsed_us, std::numeric_limits<std::uint32_t>::max()));
        sample.status = GpuTimeStatus::ready;
        if (last_timed_frame == 0 ||
            static_cast<std::int32_t>(id - last_timed_frame) > 0) {
          last_timed_frame = id;
          last_gpu_us = sample.elapsed_us;
        }
      }
    }
  }

  static int poll_gpu(SceSize, void* arg) {
    Impl& self = **static_cast<Impl**>(arg);
    while (!self.stop_gpu_poller.load(std::memory_order_relaxed)) {
      self.observe_gpu_completions();
      sceKernelDelayThread(kGpuPollIntervalUs);
    }
    return 0;
  }

  void start_gpu_timing() {
    gpu_notifications = sceGxmGetNotificationRegion();
    if (!gpu_notifications) {
      return;
    }
    for (unsigned int i = 0; i < kBufferCount; ++i) {
      gpu_notifications[i] = 0;
    }
    gpu_poller = sceKernelCreateThread("srhd_gpu", poll_gpu, 0x10000100, 4096,
                                      0, SCE_KERNEL_CPU_MASK_USER_2, nullptr);
    if (gpu_poller >= 0) {
      Impl* self = this;
      if (sceKernelStartThread(gpu_poller, sizeof self, &self) < 0) {
        sceKernelDeleteThread(gpu_poller);
        gpu_poller = -1;
      }
    }
  }

  void stop_gpu_timing() {
    if (gpu_poller >= 0) {
      stop_gpu_poller.store(true, std::memory_order_relaxed);
      sceKernelWaitThreadEnd(gpu_poller, nullptr, nullptr);
      sceKernelDeleteThread(gpu_poller);
      gpu_poller = -1;
      observe_gpu_completions();
      std::lock_guard lock(gpu_timing_mutex);
      for (GpuTiming& sample : gpu_timing) {
        if (sample.status == GpuTimeStatus::pending) {
          sample.status = GpuTimeStatus::lost;
        }
      }
    }
    gpu_notifications = nullptr;
  }

  Block allocate(SceKernelMemBlockType type, std::size_t size,
                 std::size_t alignment, MapKind map,
                 unsigned int* usse_offset = nullptr) {
    if (size > std::numeric_limits<SceSize>::max() - alignment) {
      fail("sceKernelAllocMemBlock", "size overflow");
    }
    const std::size_t bytes = align_up(size, alignment);
    const SceUID uid =
        sceKernelAllocMemBlock("srhdgxm", type, static_cast<SceSize>(bytes), nullptr);
    if (uid < 0) {
      fail_sce("sceKernelAllocMemBlock", uid);
    }
    void* base = nullptr;
    const int base_rc = sceKernelGetMemBlockBase(uid, &base);
    if (base_rc < 0) {
      sceKernelFreeMemBlock(uid);
      fail_sce("sceKernelGetMemBlockBase", base_rc);
    }
    int map_rc = 0;
    switch (map) {
    case MapKind::kGpu:
      map_rc = sceGxmMapMemory(base, static_cast<SceSize>(bytes),
                               SCE_GXM_MEMORY_ATTRIB_RW);
      break;
    case MapKind::kVertexUsse:
      map_rc = sceGxmMapVertexUsseMemory(base, static_cast<SceSize>(bytes),
                                         usse_offset);
      break;
    case MapKind::kFragmentUsse:
      map_rc = sceGxmMapFragmentUsseMemory(base, static_cast<SceSize>(bytes),
                                           usse_offset);
      break;
    case MapKind::kNone:
      break;
    }
    if (map_rc < 0) {
      sceKernelFreeMemBlock(uid);
      fail_sce("sceGxmMapMemory/USSE", map_rc);
    }
    blocks.push_back(Block{uid, base, bytes, map});
    return blocks.back();
  }

  Block cdram(std::size_t size) {
    return allocate(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, size, kCdramAlign,
                    MapKind::kGpu);
  }

  Block user(std::size_t size) {
    return allocate(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, size, kUserAlign,
                    MapKind::kGpu);
  }

  Program load_program(const std::string& path) {
    FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) {
      fail("open " + path, std::strerror(errno));
    }
    std::setvbuf(file, nullptr, _IONBF, 0);
    if (std::fseek(file, 0, SEEK_END) != 0) {
      std::fclose(file);
      fail("seek " + path, std::strerror(errno));
    }
    const long length = std::ftell(file);
    if (length <= 0 || std::fseek(file, 0, SEEK_SET) != 0) {
      std::fclose(file);
      fail("read " + path, "empty or unseekable shader");
    }
    void* data = std::malloc(static_cast<std::size_t>(length));
    if (!data) {
      std::fclose(file);
      fail("read " + path, "out of memory");
    }
    const bool read_ok =
        std::fread(data, 1, static_cast<std::size_t>(length), file) ==
        static_cast<std::size_t>(length);
    std::fclose(file);
    if (!read_ok) {
      std::free(data);
      fail("read " + path, "short read");
    }
    const SceGxmProgram* program = static_cast<const SceGxmProgram*>(data);
    SceGxmShaderPatcherId id = 0;
    const int rc =
        sceGxmShaderPatcherRegisterProgram(patcher, program, &id);
    if (rc < 0) {
      std::free(data);
      fail_sce("sceGxmShaderPatcherRegisterProgram(" + path + ")", rc);
    }
    return Program{id, program, data};
  }

  const SceGxmProgramParameter* find_attribute(const Program& program,
                                                SceGxmParameterSemantic semantic,
                                                unsigned int index,
                                                const char* fallback_name) {
    const SceGxmProgramParameter* parameter =
        sceGxmProgramFindParameterBySemantic(program.program, semantic, index);
    if (!parameter && fallback_name) {
      parameter =
          sceGxmProgramFindParameterByName(program.program, fallback_name);
    }
    if (!parameter || sceGxmProgramParameterGetCategory(parameter) !=
                          SCE_GXM_PARAMETER_CATEGORY_ATTRIBUTE) {
      fail("find attribute", "missing vertex attribute in shader");
    }
    return parameter;
  }

  void initialize(const GxmConfig& cfg) {
    config = cfg;

    SceGxmInitializeParams init_params{};
    init_params.flags = SCE_GXM_INITIALIZE_FLAG_DEFAULT;
    init_params.displayQueueMaxPendingCount = kBufferCount - 1;
    init_params.displayQueueCallback = display_callback;
    init_params.displayQueueCallbackDataSize = sizeof(DisplayData);
    init_params.parameterBufferSize = SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE;
    check("sceGxmInitialize", sceGxmInitialize(&init_params));
    gxm_initialized = true;

    host_mem = std::malloc(SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE);
    if (!host_mem) {
      fail("context host memory", "out of memory");
    }
    const Block vdm = user(SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE);
    const Block vertex_ring = user(SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE);
    const Block fragment_ring = user(SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE);
    unsigned int fragment_usse_offset = 0;
    unsigned int vertex_usse_offset = 0;
    unsigned int ring_offset = 0;
    const Block usse_ring =
        allocate(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
                 SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE, kUserAlign,
                 MapKind::kFragmentUsse, &ring_offset);
    const Block usse_vertex =
        allocate(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, kUsseBytes,
                 kUserAlign, MapKind::kVertexUsse, &vertex_usse_offset);
    const Block usse_fragment =
        allocate(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, kUsseBytes,
                 kUserAlign, MapKind::kFragmentUsse, &fragment_usse_offset);

    SceGxmContextParams context_params{};
    context_params.hostMem = host_mem;
    context_params.hostMemSize = SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE;
    context_params.vdmRingBufferMem = vdm.base;
    context_params.vdmRingBufferMemSize = SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE;
    context_params.vertexRingBufferMem = vertex_ring.base;
    context_params.vertexRingBufferMemSize =
        SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE;
    context_params.fragmentRingBufferMem = fragment_ring.base;
    context_params.fragmentRingBufferMemSize =
        SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE;
    context_params.fragmentUsseRingBufferMem = usse_ring.base;
    context_params.fragmentUsseRingBufferMemSize = usse_ring.bytes;
    context_params.fragmentUsseRingBufferOffset = ring_offset;
    check("sceGxmCreateContext", sceGxmCreateContext(&context_params, &context));

    for (unsigned int i = 0; i < kBufferCount; ++i) {
      const Block fb = allocate(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
                                kFramebufferBytes, kFramebufferAlign,
                                MapKind::kGpu);
      framebuffer[i] = fb.base;
      display[i].address = fb.base;
      check("sceGxmColorSurfaceInit",
            sceGxmColorSurfaceInit(
                &color[i], SCE_GXM_COLOR_FORMAT_A8B8G8R8,
                SCE_GXM_COLOR_SURFACE_LINEAR, SCE_GXM_COLOR_SURFACE_SCALE_NONE,
                SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT, kWidth, kHeight, kWidth,
                fb.base));
      check("sceGxmSyncObjectCreate", sceGxmSyncObjectCreate(&sync[i]));
    }

    const std::uint32_t depth_width =
        (kWidth + SCE_GXM_TILE_SIZEX - 1) / SCE_GXM_TILE_SIZEX *
        SCE_GXM_TILE_SIZEX;
    const std::uint32_t depth_height =
        (kHeight + SCE_GXM_TILE_SIZEY - 1) / SCE_GXM_TILE_SIZEY *
        SCE_GXM_TILE_SIZEY;
    const Block depth_data =
        user(static_cast<std::size_t>(depth_width) * depth_height * 4);
    check("sceGxmDepthStencilSurfaceInit",
          sceGxmDepthStencilSurfaceInit(
              &depth, SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
              SCE_GXM_DEPTH_STENCIL_SURFACE_TILED, depth_width, depth_data.base,
              nullptr));
    sceGxmDepthStencilSurfaceSetBackgroundDepth(&depth, 1.0f);
    sceGxmDepthStencilSurfaceSetBackgroundStencil(&depth, 0);

    SceGxmRenderTargetParams target_params{};
    target_params.width = kWidth;
    target_params.height = kHeight;
    target_params.scenesPerFrame = 1;
    target_params.multisampleMode = SCE_GXM_MULTISAMPLE_NONE;
    target_params.driverMemBlock = static_cast<SceUID>(-1);
    check("sceGxmCreateRenderTarget",
          sceGxmCreateRenderTarget(&target_params, &target));

    const Block patcher_buffer = user(kPatcherBytes);
    SceGxmShaderPatcherParams patcher_params{};
    patcher_params.hostAllocCallback = patcher_alloc;
    patcher_params.hostFreeCallback = patcher_free;
    patcher_params.bufferMem = patcher_buffer.base;
    patcher_params.bufferMemSize = static_cast<SceSize>(patcher_buffer.bytes);
    patcher_params.vertexUsseMem = usse_vertex.base;
    patcher_params.vertexUsseMemSize = static_cast<SceSize>(usse_vertex.bytes);
    patcher_params.vertexUsseOffset = vertex_usse_offset;
    patcher_params.fragmentUsseMem = usse_fragment.base;
    patcher_params.fragmentUsseMemSize =
        static_cast<SceSize>(usse_fragment.bytes);
    patcher_params.fragmentUsseOffset = fragment_usse_offset;
    check("sceGxmShaderPatcherCreate",
          sceGxmShaderPatcherCreate(&patcher_params, &patcher));

    sprite_v = load_program(config.sprite_vertex);
    sprite_f = load_program(config.sprite_fragment);
    clear_v = load_program(config.clear_vertex);
    clear_f = load_program(config.clear_fragment);

    const SceGxmProgramParameter* position = find_attribute(
        sprite_v, SCE_GXM_PARAMETER_SEMANTIC_POSITION, 0, "position");
    const SceGxmProgramParameter* uv = find_attribute(
        sprite_v, SCE_GXM_PARAMETER_SEMANTIC_TEXCOORD, 0, "uv");
    SceGxmVertexAttribute sprite_attributes[2]{};
    sprite_attributes[0].streamIndex = 0;
    sprite_attributes[0].offset = 0;
    sprite_attributes[0].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
    sprite_attributes[0].componentCount = 2;
    sprite_attributes[0].regIndex =
        static_cast<std::uint16_t>(sceGxmProgramParameterGetResourceIndex(position));
    sprite_attributes[1].streamIndex = 0;
    sprite_attributes[1].offset = 8;
    sprite_attributes[1].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
    sprite_attributes[1].componentCount = 2;
    sprite_attributes[1].regIndex =
        static_cast<std::uint16_t>(sceGxmProgramParameterGetResourceIndex(uv));
    SceGxmVertexStream sprite_stream{};
    sprite_stream.stride = 16;
    sprite_stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
    check("sceGxmShaderPatcherCreateVertexProgram(sprite)",
          sceGxmShaderPatcherCreateVertexProgram(
              patcher, sprite_v.id, sprite_attributes, 2, &sprite_stream, 1,
              &sprite_vertex));
    check("sceGxmShaderPatcherCreateFragmentProgram(sprite)",
          sceGxmShaderPatcherCreateFragmentProgram(
              patcher, sprite_f.id, SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
              SCE_GXM_MULTISAMPLE_NONE, nullptr, sprite_v.program,
              &sprite_fragment));

    screen_parameter =
        sceGxmProgramFindParameterByName(sprite_v.program, "uScreen");
    if (!screen_parameter ||
        sceGxmProgramParameterGetCategory(screen_parameter) !=
            SCE_GXM_PARAMETER_CATEGORY_UNIFORM) {
      fail("find uniform", "uScreen is missing from the sprite shader");
    }

    const SceGxmProgramParameter* clear_position = find_attribute(
        clear_v, SCE_GXM_PARAMETER_SEMANTIC_POSITION, 0, "aPosition");
    SceGxmVertexAttribute clear_attribute{};
    clear_attribute.streamIndex = 0;
    clear_attribute.offset = 0;
    clear_attribute.format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
    clear_attribute.componentCount = 2;
    clear_attribute.regIndex = static_cast<std::uint16_t>(
        sceGxmProgramParameterGetResourceIndex(clear_position));
    SceGxmVertexStream clear_stream{};
    clear_stream.stride = 8;
    clear_stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
    check("sceGxmShaderPatcherCreateVertexProgram(clear)",
          sceGxmShaderPatcherCreateVertexProgram(
              patcher, clear_v.id, &clear_attribute, 1, &clear_stream, 1,
              &clear_vertex));
    check("sceGxmShaderPatcherCreateFragmentProgram(clear)",
          sceGxmShaderPatcherCreateFragmentProgram(
              patcher, clear_f.id, SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
              SCE_GXM_MULTISAMPLE_NONE, nullptr, clear_v.program,
              &clear_fragment));

    const Block clear_memory = user(kBlockBytes);
    clear_block = clear_memory.base;
    std::memcpy(clear_block, kClearPositions, sizeof kClearPositions);
    std::memcpy(static_cast<std::uint8_t*>(clear_block) + kClearIndexOffset,
                kClearIndices, sizeof kClearIndices);
    for (unsigned int i = 0; i < kBufferCount; ++i) {
      const Block quads = user(kBlockBytes);
      quad_blocks[i].push_back(quads.base);
    }

    start_gpu_timing();
    initialized = true;
  }

  void shutdown() {
    if (context) {
      sceGxmDisplayQueueFinish();
      sceGxmFinish(context);
    }
    stop_gpu_timing();
    if (patcher) {
      if (clear_fragment) {
        sceGxmShaderPatcherReleaseFragmentProgram(patcher, clear_fragment);
      }
      if (clear_vertex) {
        sceGxmShaderPatcherReleaseVertexProgram(patcher, clear_vertex);
      }
      if (sprite_fragment) {
        sceGxmShaderPatcherReleaseFragmentProgram(patcher, sprite_fragment);
      }
      if (sprite_vertex) {
        sceGxmShaderPatcherReleaseVertexProgram(patcher, sprite_vertex);
      }
      for (Program* program : {&clear_f, &clear_v, &sprite_f, &sprite_v}) {
        if (program->data) {
          sceGxmShaderPatcherUnregisterProgram(patcher, program->id);
        }
      }
      sceGxmShaderPatcherDestroy(patcher);
    }
    if (target) {
      sceGxmDestroyRenderTarget(target);
    }
    for (unsigned int i = 0; i < kBufferCount; ++i) {
      if (sync[i]) {
        sceGxmSyncObjectDestroy(sync[i]);
      }
    }
    if (context) {
      sceGxmDestroyContext(context);
    }
    if (gxm_initialized) {
      sceGxmTerminate();
    }
    for (Program* program : {&clear_f, &clear_v, &sprite_f, &sprite_v}) {
      std::free(program->data);
      *program = Program{};
    }
    for (const Block& block : blocks) {
      switch (block.map) {
      case MapKind::kGpu:
        sceGxmUnmapMemory(block.base);
        break;
      case MapKind::kVertexUsse:
        sceGxmUnmapVertexUsseMemory(block.base);
        break;
      case MapKind::kFragmentUsse:
        sceGxmUnmapFragmentUsseMemory(block.base);
        break;
      case MapKind::kNone:
        break;
      }
      sceKernelFreeMemBlock(block.uid);
    }
    std::free(host_mem);

    textures.clear();
    blocks.clear();
    host_mem = nullptr;
    context = nullptr;
    patcher = nullptr;
    target = nullptr;
    sprite_vertex = nullptr;
    sprite_fragment = nullptr;
    clear_vertex = nullptr;
    clear_fragment = nullptr;
    screen_parameter = nullptr;
    clear_block = nullptr;
    for (unsigned int i = 0; i < kBufferCount; ++i) {
      sync[i] = nullptr;
      framebuffer[i] = nullptr;
      display[i].address = nullptr;
      quad_blocks[i].clear();
    }
    quad_count = 0;
    front = 0;
    back = 0;
    next_handle = 1;
    frame_open = false;
    initialized = false;
    gxm_initialized = false;
  }

  slice::TextureHandle upload(const slice::Image& image) {
    if (image.width == 0 || image.height == 0) {
      return slice::kInvalidTexture;
    }
    if (!initialized) {
      fail("upload", "renderer is not initialized");
    }
    if (image.format != slice::PixelFormat::kBgra8888) {
      fail("upload", "unsupported pixel format");
    }
    const std::size_t source_stride =
        static_cast<std::size_t>(image.width) * 4;
    if (image.stride_bytes != source_stride ||
        image.pixels.size() != source_stride * image.height) {
      fail("upload", "image size or stride mismatch");
    }
    const std::size_t gpu_stride =
        align_up(std::max<std::uint32_t>(image.width, kTexelAlign), kTexelAlign) *
        4;
    if (image.height > std::numeric_limits<std::size_t>::max() / gpu_stride) {
      fail("upload", "texture size overflow");
    }
    const std::size_t needed = gpu_stride * image.height;

    Block block;
    try {
      block = cdram(needed);
    } catch (const std::runtime_error&) {
      block = user(needed);
    }
    std::uint8_t* destination = static_cast<std::uint8_t*>(block.base);
    for (std::uint32_t y = 0; y < image.height; ++y) {
      std::uint8_t* row = destination + static_cast<std::size_t>(y) * gpu_stride;
      std::memcpy(row, image.pixels.data() + static_cast<std::size_t>(y) * source_stride,
                  source_stride);
      std::memset(row + source_stride, 0, gpu_stride - source_stride);
    }

    SceGxmTexture descriptor{};
    check("sceGxmTextureInitLinear",
          sceGxmTextureInitLinear(
              // BGRA bytes form an A8R8G8B8 word on little-endian ARM.
              &descriptor, block.base, SCE_GXM_TEXTURE_FORMAT_A8R8G8B8,
              image.width, image.height, 1));
    sceGxmTextureSetMinFilter(&descriptor, SCE_GXM_TEXTURE_FILTER_LINEAR);
    sceGxmTextureSetMagFilter(&descriptor, SCE_GXM_TEXTURE_FILTER_LINEAR);
    sceGxmTextureSetMipFilter(&descriptor, SCE_GXM_TEXTURE_MIP_FILTER_DISABLED);
    sceGxmTextureSetUAddrMode(&descriptor, SCE_GXM_TEXTURE_ADDR_CLAMP);
    sceGxmTextureSetVAddrMode(&descriptor, SCE_GXM_TEXTURE_ADDR_CLAMP);

    const slice::TextureHandle handle = next_handle++;
    if (handle == slice::kInvalidTexture) {
      fail("upload", "texture handle exhausted");
    }
    Texture record;
    record.descriptor = descriptor;
    record.data = block.base;
    record.stride = gpu_stride;
    record.width = image.width;
    record.height = image.height;
    textures.emplace(handle, record);
    return handle;
  }

  bool update(slice::TextureHandle handle, const slice::Image& image) {
    if (!initialized) {
      return false;
    }
    const auto found = textures.find(handle);
    if (handle == slice::kInvalidTexture || found == textures.end()) {
      return false;
    }
    Texture& texture = found->second;
    if (image.format != slice::PixelFormat::kBgra8888 ||
        image.width != texture.width || image.height != texture.height) {
      return false;
    }
    const std::size_t source_stride =
        static_cast<std::size_t>(image.width) * 4;
    if (image.stride_bytes != source_stride ||
        image.pixels.size() != source_stride * image.height) {
      return false;
    }
    // The GPU may still read the old contents from any in-flight buffer.
    sceGxmFinish(context);
    std::uint8_t* destination = static_cast<std::uint8_t*>(texture.data);
    for (std::uint32_t y = 0; y < image.height; ++y) {
      std::uint8_t* row = destination + static_cast<std::size_t>(y) * texture.stride;
      std::memcpy(row, image.pixels.data() + static_cast<std::size_t>(y) * source_stride,
                  source_stride);
      std::memset(row + source_stride, 0, texture.stride - source_stride);
    }
    return true;
  }

  void begin_frame() {
    if (!initialized) {
      fail("begin_frame", "renderer is not initialized");
    }
    if (frame_open) {
      fail("begin_frame", "a frame is already in progress");
    }
    // The CPU writes the quad vertices before the next scene can read them.
    if (buffer_frame[back] != 0) {
      if (!gpu_notifications) {
        sceGxmFinish(context);
      } else if (gpu_notifications[back] != buffer_frame[back]) {
        const SceGxmNotification previous{
            &gpu_notifications[back], buffer_frame[back]};
        check("sceGxmNotificationWait", sceGxmNotificationWait(&previous));
      }
    }
    check("sceGxmBeginScene",
          sceGxmBeginScene(context, 0, target, nullptr, nullptr, sync[back],
                           &color[back], &depth));
    frame_open = true;
    quad_count = 0;
    clear();
  }

  void clear() {
    sceGxmSetCullMode(context, SCE_GXM_CULL_NONE);
    sceGxmSetFrontDepthFunc(context, SCE_GXM_DEPTH_FUNC_ALWAYS);
    sceGxmSetBackDepthFunc(context, SCE_GXM_DEPTH_FUNC_ALWAYS);
    sceGxmSetFrontDepthWriteEnable(context, SCE_GXM_DEPTH_WRITE_DISABLED);
    sceGxmSetBackDepthWriteEnable(context, SCE_GXM_DEPTH_WRITE_DISABLED);
    sceGxmSetVertexProgram(context, clear_vertex);
    sceGxmSetFragmentProgram(context, clear_fragment);
    check("sceGxmSetVertexStream(clear)",
          sceGxmSetVertexStream(context, 0, clear_block));
    check("sceGxmDraw(clear)",
          sceGxmDraw(context, SCE_GXM_PRIMITIVE_TRIANGLES,
                     SCE_GXM_INDEX_FORMAT_U16,
                     static_cast<std::uint8_t*>(clear_block) + kClearIndexOffset,
                     3));
  }

  void draw(slice::TextureHandle handle, float x, float y, float w, float h) {
    if (!initialized || !frame_open) {
      fail("draw", "no frame in progress");
    }
    const auto found = textures.find(handle);
    if (handle == slice::kInvalidTexture || found == textures.end()) {
      std::fprintf(stderr, "srhd::render::GxmRenderer: invalid texture %u, skipping draw\n",
                   handle);
      return;
    }
    if (!(w > 0.0f) || !(h > 0.0f)) {
      std::fprintf(stderr, "srhd::render::GxmRenderer: empty draw rect for texture %u\n",
                   handle);
      return;
    }

    const float vertices[4][4] = {
        {x, y, 0.0f, 0.0f},       {x + w, y, 1.0f, 0.0f},
        {x + w, y + h, 1.0f, 1.0f}, {x, y + h, 0.0f, 1.0f}};
    const std::size_t block_index = quad_count / kQuadsPerBlock;
    if (block_index == quad_blocks[back].size()) {
      quad_blocks[back].push_back(user(kBlockBytes).base);
    }
    // Keep vertices referenced by earlier GPU commands intact until completion.
    std::uint8_t* quad =
        static_cast<std::uint8_t*>(quad_blocks[back][block_index]) +
        (quad_count % kQuadsPerBlock) * kQuadBytes;
    ++quad_count;
    std::memcpy(quad, vertices, sizeof vertices);
    std::memcpy(quad + kQuadIndexOffset, kQuadIndices, sizeof kQuadIndices);

    sceGxmSetVertexProgram(context, sprite_vertex);
    sceGxmSetFragmentProgram(context, sprite_fragment);
    sceGxmSetCullMode(context, SCE_GXM_CULL_NONE);
    sceGxmSetFrontDepthFunc(context, SCE_GXM_DEPTH_FUNC_ALWAYS);
    sceGxmSetBackDepthFunc(context, SCE_GXM_DEPTH_FUNC_ALWAYS);
    sceGxmSetFrontDepthWriteEnable(context, SCE_GXM_DEPTH_WRITE_DISABLED);
    sceGxmSetBackDepthWriteEnable(context, SCE_GXM_DEPTH_WRITE_DISABLED);

    const float screen[4] = {2.0f / kWidth, -2.0f / kHeight, -1.0f, 1.0f};
    void* vertex_uniforms = nullptr;
    check("sceGxmReserveVertexDefaultUniformBuffer",
          sceGxmReserveVertexDefaultUniformBuffer(context, &vertex_uniforms));
    check("sceGxmSetUniformDataF(uScreen)",
          sceGxmSetUniformDataF(vertex_uniforms, screen_parameter, 0, 4,
                                screen));
    void* fragment_uniforms = nullptr;
    check("sceGxmReserveFragmentDefaultUniformBuffer",
          sceGxmReserveFragmentDefaultUniformBuffer(context, &fragment_uniforms));
    check("sceGxmSetFragmentTexture",
          sceGxmSetFragmentTexture(context, 0, &found->second.descriptor));
    check("sceGxmSetVertexStream(quad)",
          sceGxmSetVertexStream(context, 0, quad));
    check("sceGxmDraw(quad)",
          sceGxmDraw(context, SCE_GXM_PRIMITIVE_TRIANGLES,
                     SCE_GXM_INDEX_FORMAT_U16, quad + kQuadIndexOffset, 6));
  }

  void end_frame() {
    if (!initialized || !frame_open) {
      fail("end_frame", "no frame in progress");
    }
    const std::uint32_t next_id = submitted_frame == UINT32_MAX
                                      ? 1
                                      : submitted_frame + 1;
    if (gpu_poller >= 0) {
      std::lock_guard lock(gpu_timing_mutex);
      gpu_timing[next_id % kGpuTimingRecords] = {
          next_id, back, sceKernelGetProcessTimeWide(), 0, GpuTimeStatus::pending};
    }
    SceGxmNotification notification{
        gpu_notifications ? &gpu_notifications[back] : nullptr, next_id};
    check("sceGxmEndScene",
          sceGxmEndScene(context, nullptr,
                         gpu_notifications ? &notification : nullptr));
    frame_open = false;
    buffer_frame[back] = next_id;
    {
      std::lock_guard lock(gpu_timing_mutex);
      submitted_frame = next_id;
    }
    check("sceGxmDisplayQueueAddEntry",
          sceGxmDisplayQueueAddEntry(sync[front], sync[back], &display[back]));
    front = back;
    back = (back + 1) % kBufferCount;
  }
};

GxmRenderer::GxmRenderer(const GxmConfig& config)
    : impl_(std::make_unique<Impl>()) {
  try {
    impl_->initialize(config);
  } catch (...) {
    impl_->shutdown();
    throw;
  }
}

GxmRenderer::~GxmRenderer() {
  try {
    shutdown();
  } catch (const std::exception& error) {
    std::fprintf(stderr, "srhd::render::GxmRenderer: shutdown: %s\n",
                 error.what());
  }
}

slice::TextureHandle GxmRenderer::upload(const slice::Image& image) {
  return impl_->upload(image);
}

bool GxmRenderer::update(slice::TextureHandle texture,
                         const slice::Image& image) {
  return impl_->update(texture, image);
}

void GxmRenderer::begin_frame() { impl_->begin_frame(); }

void GxmRenderer::draw(slice::TextureHandle texture, float x, float y,
                       float width, float height) {
  impl_->draw(texture, x, y, width, height);
}

void GxmRenderer::end_frame() { impl_->end_frame(); }

std::uint32_t GxmRenderer::frame_id() const noexcept {
  std::lock_guard lock(impl_->gpu_timing_mutex);
  return impl_->submitted_frame;
}

GpuTimeStatus GxmRenderer::read_gpu_time(std::uint32_t id,
                                        std::uint32_t& time_us) const noexcept {
  std::lock_guard lock(impl_->gpu_timing_mutex);
  const auto& sample = impl_->gpu_timing[id % kGpuTimingRecords];
  if (sample.id != id || id == 0 ||
      static_cast<std::int32_t>(id - impl_->submitted_frame) > 0) {
    return GpuTimeStatus::lost;
  }
  if (sample.status == GpuTimeStatus::ready) {
    time_us = sample.elapsed_us;
  }
  return sample.status;
}

std::uint64_t GxmRenderer::gpu_time_us() const {
  std::lock_guard lock(impl_->gpu_timing_mutex);
  return impl_->last_gpu_us;
}

void GxmRenderer::shutdown() { impl_->shutdown(); }

} // namespace srhd::render
