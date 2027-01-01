// Shared Vulkan renderer core for fletch_linux and fletch_android.
// Canonical source: c_shared/fletch_vk_core.inc (sync via ./scripts/sync_shims.sh).
//
// Platform host must define before including:
//   FLETCH_VK_WIN, FLETCH_VK_TYPE(name), FLETCH_VK_FN(name),
//   FLETCH_VK_WL_SCALE(win), FLETCH_VK_IS_ANDROID,
//   FLETCH_VK_SC_ENABLED(win), FLETCH_VK_WANT_SC(win, phys)

#if defined(FLETCH_VK_DECL_TYPES)

#if FLETCH_HAVE_VK_RENDER
#define FLETCH_VK_FRAMES_IN_FLIGHT 3u

typedef struct FletchVkAlloc {
    VkDeviceMemory mem;
    VkDeviceSize off;
    VkDeviceSize size;
    void *mapped;
    uint32_t slab_plus_one; // 0 = dedicated, else slab index + 1
} FletchVkAlloc;

typedef struct FletchVkSlabRange {
    VkDeviceSize off;
    VkDeviceSize size;
} FletchVkSlabRange;

typedef struct FletchVkSlab {
    VkDeviceMemory mem;
    VkDeviceSize cap;
    uint32_t mem_type;
    uint8_t is_image;
    uint8_t host_visible;
    void *mapped;
    FletchVkSlabRange *free_list;
    size_t free_len;
    size_t free_cap;
    size_t live_allocs;
} FletchVkSlab;

typedef struct FletchVkRetiredBuf {
    VkBuffer buf;
    FletchVkAlloc alloc;
} FletchVkRetiredBuf;

typedef struct FletchVkRetiredImg {
    VkImage img;
    VkImageView view;
    FletchVkAlloc alloc;
} FletchVkRetiredImg;

typedef struct FletchVkS0CacheEntry {
    VkImageView view;
    VkSampler samp;
    VkDescriptorSet ds;
} FletchVkS0CacheEntry;

typedef struct FletchVkS1CacheKey {
    VkImageView views[11];
    VkSampler samps[8];
} FletchVkS1CacheKey;

typedef struct FletchVkS1CacheEntry {
    uint64_t hash;
    uint8_t used;
    FletchVkS1CacheKey key;
    VkDescriptorSet ds;
} FletchVkS1CacheEntry;

typedef struct FletchVkFrame {
    VkCommandPool cmd_pool;
    VkCommandBuffer cb;
    VkFence fence;
    VkSemaphore sem_acq;
    uint64_t submitted_seq;

    VkBuffer arena_buf;
    VkDeviceMemory arena_mem;
    uint8_t *arena_ptr;
    VkDeviceSize arena_cap;
    VkDeviceSize arena_off;
    uint32_t arena_gen;
    uint8_t arena_zero_ready;
    VkDeviceSize arena_sky_zero_off;
    VkDeviceSize arena_ubo_zero_off;
    VkDeviceSize arena_reserved;

    VkBuffer inst_buf;
    VkDeviceMemory inst_mem;
    uint8_t *inst_ptr;
    VkDeviceSize inst_cap;
    VkDeviceSize inst_off;
    VkDeviceSize inst_window;

    uint8_t env_cache_valid;
    VkDeviceSize env_cache_off;
    FLETCH_VK_TYPE(EnvShadowUniforms) env_cache_val;
    uint8_t ext_cache_valid;
    VkDeviceSize ext_cache_off;
    FLETCH_VK_TYPE(Ext3DUniforms) ext_cache_val;
    uint8_t c3d_params_valid;
    VkDeviceSize c3d_params_off;
    uint8_t c3d_params_val[1024];

    FletchVkS0CacheEntry *s0_cache;
    size_t s0_cache_cap;
    size_t s0_cache_len;
    FletchVkS1CacheEntry *s1_cache;
    size_t s1_cache_cap;
    size_t s1_cache_len;

    VkBuffer vb2d_buf;
    VkDeviceMemory vb2d_mem;
    uint8_t *vb2d_ptr;
    VkDeviceSize vb2d_cap;
    VkDeviceSize vb2d_off;

    VkBuffer ib2d_buf;
    VkDeviceMemory ib2d_mem;
    uint8_t *ib2d_ptr;
    VkDeviceSize ib2d_cap;
    VkDeviceSize ib2d_off;

    VkDescriptorPool *desc_pools;
    size_t desc_pool_len;
    size_t desc_pool_cap;
    size_t desc_pool_cur;

    FletchVkRetiredBuf *retired_bufs;
    size_t retired_buf_len;
    size_t retired_buf_cap;

    FletchVkRetiredImg *retired_imgs;
    size_t retired_img_len;
    size_t retired_img_cap;

    VkFramebuffer *retired_fbs;
    size_t retired_fb_len;
    size_t retired_fb_cap;

    VkPipeline *retired_pipes;
    size_t retired_pipe_len;
    size_t retired_pipe_cap;

    VkShaderModule *retired_sh_mods;
    size_t retired_sh_mod_len;
    size_t retired_sh_mod_cap;

    VkDescriptorSet *retired_descs;
    size_t retired_desc_len;
    size_t retired_desc_cap;
} FletchVkFrame;

typedef struct FletchVkTexSlot {
    VkImage image;
    FletchVkAlloc alloc;
    VkImageView view;
    VkDescriptorSet desc;
    VkImageLayout layout;
    uint32_t width;
    uint32_t height;
    uint32_t mip_levels;
    uint32_t gen;
    uint32_t alive;
    uint8_t filter; // 0=Point, 1=Bilinear, 2=Trilinear
    uint8_t wrap;   // 0=Clamp, 1=Repeat
    uint8_t rt_owned;
    uint8_t is_depth;
    uint8_t is_compressed;
    uint8_t aniso;
    uint8_t is_srgb;
} FletchVkTexSlot;

typedef struct FletchVkSkinVert {
    uint8_t j0;
    uint8_t j1;
    uint8_t j2;
    uint8_t j3;
    float wx;
    float wy;
    float wz;
    float ww;
} FletchVkSkinVert;
_Static_assert(sizeof(FletchVkSkinVert) == 20u, "FletchVkSkinVert must be 20 bytes");

typedef struct FletchVkMeshSlot {
    VkBuffer vbuf;
    FletchVkAlloc valloc;
    VkBuffer ibuf;
    FletchVkAlloc ialloc;
    VkBuffer tbuf;
    FletchVkAlloc talloc;
    VkBuffer sbuf;
    FletchVkAlloc salloc;
    size_t vbuf_cap;
    size_t ibuf_cap;
    size_t tbuf_cap;
    size_t sbuf_cap;
    VkBuffer dyn_vbuf[FLETCH_VK_FRAMES_IN_FLIGHT];
    FletchVkAlloc dyn_valloc[FLETCH_VK_FRAMES_IN_FLIGHT];
    size_t dyn_vcap[FLETCH_VK_FRAMES_IN_FLIGHT];
    VkBuffer dyn_ibuf[FLETCH_VK_FRAMES_IN_FLIGHT];
    FletchVkAlloc dyn_ialloc[FLETCH_VK_FRAMES_IN_FLIGHT];
    size_t dyn_icap[FLETCH_VK_FRAMES_IN_FLIGHT];
    uint64_t dyn_drawn_frame[FLETCH_VK_FRAMES_IN_FLIGHT];
    uint32_t active_dyn_slot;
    uint8_t is_dynamic;
    uint32_t vert_count;
    uint32_t index_count;
    uint32_t tang_count;
    uint32_t skin_count;
    uint32_t gen;
    uint32_t alive;
} FletchVkMeshSlot;

typedef struct FletchVkRtSlot {
    VkImage depth_img;
    VkDeviceMemory depth_mem;
    VkImageView depth_view;
    VkImageView depth_fb_view;
    VkImageLayout depth_layout;
    VkImage msaa_color_img;
    VkDeviceMemory msaa_color_mem;
    VkImageView msaa_color_view;
    VkImageLayout msaa_color_layout;
    VkImage msaa_depth_img;
    VkDeviceMemory msaa_depth_mem;
    VkImageView msaa_depth_view;
    VkImageView msaa_depth_sample_view;
    VkImageLayout msaa_depth_layout;
    VkFramebuffer depth_res_fb;
    VkDescriptorSet depth_res_desc;
    uint32_t msaa_samples;
    VkFramebuffer fb;
    uint32_t tex_slot;
    uint32_t tex_gen;
    uint32_t depth_tex_slot;
    uint32_t depth_tex_gen;
    uint8_t hdr;
    uint8_t msaa_depth_dirty;
    uint8_t pad_rt[2];
    uint32_t width;
    uint32_t height;
    uint32_t gen;
    uint32_t alive;
    int32_t pending_clear;
    uint8_t clear_rgba[4];
} FletchVkRtSlot;

typedef struct FletchVkShaderSlot {
    VkPipeline pipes[4];
    VkPipeline pipes_msaa[4];
    VkPipeline pipes_hdr[4];
    VkPipeline pipes_msaa_hdr[4];
    VkShaderModule fs_mod;
    uint32_t gen;
    uint32_t alive;
    uint8_t is_quad;
    uint8_t uses_screen;
    uint8_t pad_sh[2];
} FletchVkShaderSlot;

typedef struct FletchVkStPipeKey {
    uint32_t sh_slot;
    uint32_t sh_gen;
    uint8_t kind;
    uint8_t blend_mode;
    uint8_t stencil_mode;
    uint8_t is_hdr;
    uint8_t is_msaa;
    uint8_t pad0[3];
} FletchVkStPipeKey;

typedef struct FletchVkStPipe {
    uint64_t hash;
    uint8_t state;
    FletchVkStPipeKey key;
    VkPipeline pipe;
} FletchVkStPipe;

typedef struct FletchVkShader3DSlot {
    VkPipeline pipes[4];
    VkPipeline pipes_inst[4];
    VkPipeline pipes_skin_inst[4];
    VkPipeline pipes_msaa[4];
    VkPipeline pipes_inst_msaa[4];
    VkPipeline pipes_skin_inst_msaa[4];
    VkPipeline pipes_hdr[4];
    VkPipeline pipes_inst_hdr[4];
    VkPipeline pipes_skin_inst_hdr[4];
    VkPipeline pipes_msaa_hdr[4];
    VkPipeline pipes_inst_msaa_hdr[4];
    VkPipeline pipes_skin_inst_msaa_hdr[4];
    VkPipeline pipe_shadow;
    VkPipeline pipe_shadow_inst;
    VkPipeline pipe_shadow_skin_inst;
    VkShaderModule vs_mod;
    VkShaderModule vsi_mod;
    VkShaderModule vsi_skin_mod;
    VkShaderModule fs_mod;
    uint32_t gen;
    uint32_t alive;
    uint32_t uses_tangent;
} FletchVkShader3DSlot;

typedef struct FletchVkDynPipeKey {
    uint32_t sh_slot;
    uint32_t sh_gen;
    uint8_t blend_mode;
    uint8_t has_inst;
    uint8_t is_hdr;
    uint8_t is_msaa;
    uint8_t depth_test;
    uint8_t depth_no_write;
    uint8_t cull_mode;
    uint8_t is_skinned;
} FletchVkDynPipeKey;

typedef struct FletchVkDynPipe {
    uint64_t hash;
    uint8_t state;
    FletchVkDynPipeKey key;
    VkPipeline pipe;
} FletchVkDynPipe;

#define FLETCH_VK_WINDOW_FIELDS \
    int32_t vk_ready; \
    int32_t vk_lost; \
    VkPhysicalDevice vk_phys; \
    VkDevice vk_dev; \
    VkQueue vk_queue; \
    uint32_t vk_qfam; \
    VkFormat vk_depth_fmt; \
    VkDeviceSize vk_ubo_align; \
    VkDeviceSize vk_ssbo_align; \
    VkDeviceSize vk_copy_align; \
    uint32_t vk_max_img_dim; \
    uint32_t vk_max_fb_w; \
    uint32_t vk_max_fb_h; \
    VkPipelineCache vk_pipe_cache; \
    VkPhysicalDeviceMemoryProperties vk_mem_props; \
    int32_t vk_mem_props_valid; \
    shaderc_compile_options_t vk_shaderc_opts; \
    uint32_t vk_msaa_dirty_rt_count; \
    VkFramebuffer vk_rp_active_fb; \
    VkRenderPass vk_rp_active_rp; \
    int32_t vk_rp_active_shadow; \
    uint32_t vk_rp_active_w; \
    uint32_t vk_rp_active_h; \
    VkPipeline vk_rp_bound_pipe; \
    VkPipelineLayout vk_rp_bound_layout; \
    VkBuffer vk_rp_bound_vb[3]; \
    VkDeviceSize vk_rp_bound_vb_off[3]; \
    VkBuffer vk_rp_bound_ib; \
    VkDeviceSize vk_rp_bound_ib_off; \
    VkDescriptorSet vk_rp_bound_ds[2]; \
    uint32_t vk_rp_bound_ds0_dyn; \
    uint32_t vk_rp_bound_ds1_dyn[5]; \
    uint8_t vk_rp_ds_valid[2]; \
    uint8_t vk_rp_vp_valid; \
    VkViewport vk_rp_vp; \
    uint8_t vk_rp_sc_valid; \
    VkRect2D vk_rp_sc; \
    uint8_t vk_rp_stref_valid; \
    uint32_t vk_rp_stref; \
    uint8_t vk_rp_pc_valid; \
    float vk_rp_pc[2]; \
    FletchVkSlab *vk_slabs; \
    size_t vk_slab_len; \
    size_t vk_slab_cap; \
    VkCommandPool vk_cmd_pool; \
    VkCommandBuffer vk_once_cb; \
    VkFence vk_once_fence; \
    FletchVkFrame vk_frames[FLETCH_VK_FRAMES_IN_FLIGHT]; \
    uint32_t vk_frame_idx; \
    int32_t vk_frame_recording; \
    int32_t vk_frame_has_cmds; \
    uint64_t vk_submit_seq; \
    VkDescriptorPool vk_desc_pool; \
    VkDescriptorSetLayout vk_dsl; \
    VkPipelineLayout vk_pipe_layout; \
    VkDescriptorSetLayout vk_sh_dsl; \
    VkPipelineLayout vk_sh_layout; \
    VkImage vk_screen_grab_img; \
    VkDeviceMemory vk_screen_grab_mem; \
    VkImageView vk_screen_grab_view; \
    uint32_t vk_screen_grab_w; \
    uint32_t vk_screen_grab_h; \
    VkFormat vk_screen_grab_fmt; \
    VkImageLayout vk_screen_grab_layout; \
    VkShaderModule vk_sh_vs; \
    VkShaderModule vk_sh_quad_vs; \
    FletchVkShaderSlot *vk_shaders; \
    size_t vk_sh_len; \
    size_t vk_sh_cap; \
    uint32_t *vk_sh_free; \
    size_t vk_sh_free_len; \
    size_t vk_sh_free_cap; \
    FletchVkShader3DSlot *vk_shaders_3d; \
    size_t vk_sh3d_len; \
    size_t vk_sh3d_cap; \
    uint32_t *vk_sh3d_free; \
    size_t vk_sh3d_free_len; \
    size_t vk_sh3d_free_cap; \
    int32_t vk_c3d_active; \
    uint32_t vk_c3d_slot; \
    uint32_t vk_c3d_gen; \
    uint32_t vk_c3d_aux_slot[8]; \
    uint32_t vk_c3d_aux_gen[8]; \
    uint32_t vk_c2d_aux_slot[4]; \
    uint32_t vk_c2d_aux_gen[4]; \
    uint32_t vk_c3d_depth_slot; \
    uint32_t vk_c3d_depth_gen; \
    FLETCH_VK_TYPE(Shader3DScene) vk_c3d_scene; \
    uint8_t vk_c3d_params[1024]; \
    VkSwapchainKHR vk_swapchain; \
    VkFormat vk_sc_fmt; \
    VkExtent2D vk_sc_extent; \
    VkImage *vk_sc_images; \
    VkSemaphore *vk_sc_sem_done; \
    uint32_t *vk_sc_img_frame; \
    uint64_t *vk_sc_img_seq; \
    uint32_t vk_sc_count; \
    int32_t vk_sc_dirty; \
    int32_t vk_sc_enabled; \
    VkRenderPass vk_rp_clear; \
    VkRenderPass vk_rp_load; \
    VkRenderPass vk_rp_msaa_clear; \
    VkRenderPass vk_rp_msaa_load; \
    VkRenderPass vk_rp_hdr_clear; \
    VkRenderPass vk_rp_hdr_load; \
    VkRenderPass vk_rp_hdr_msaa_clear; \
    VkRenderPass vk_rp_hdr_msaa_load; \
    VkRenderPass vk_rp_shadow_clear; \
    VkRenderPass vk_rp_shadow_load; \
    VkRenderPass vk_rp_depth_res; \
    VkDescriptorSetLayout vk_depth_res_dsl; \
    VkPipelineLayout vk_depth_res_layout; \
    VkPipeline vk_depth_res_pipe; \
    int32_t vk_hdr_ok; \
    int32_t vk_bc_ok; \
    int32_t vk_astc_ok; \
    int32_t vk_aniso_ok; \
    float vk_max_aniso; \
    int32_t vk_depth_sampled_ok; \
    VkSampleCountFlagBits vk_msaa_max; \
    VkDescriptorSetLayout vk_env_dsl; \
    VkPipelineLayout vk_pipe_layout_3d; \
    VkShaderModule vk_vs3; \
    VkShaderModule vk_vs3i; \
    VkShaderModule vk_vs3_skin_inst; \
    VkShaderModule vk_fs3; \
    VkShaderModule vk_fs3_opaque; \
    VkShaderModule vk_vs2; \
    VkShaderModule vk_fs2; \
    FletchVkStPipe *vk_st_pipes; \
    size_t vk_st_pipes_len; \
    size_t vk_st_pipes_tomb; \
    size_t vk_st_pipes_cap; \
    uint32_t stencil_mode; \
    uint32_t stencil_ref; \
    FletchVkDynPipe *vk_dyn_pipes; \
    size_t vk_dyn_pipes_len; \
    size_t vk_dyn_pipes_tomb; \
    size_t vk_dyn_pipes_cap; \
    VkPipeline vk_pipe2d[4]; \
    VkPipeline vk_pipe3d[4]; \
    VkPipeline vk_pipe3d_inst[4]; \
    VkPipeline vk_pipe3d_skin_inst[4]; \
    VkPipeline vk_pipe_sky; \
    VkPipeline vk_pipe2d_msaa[4]; \
    VkPipeline vk_pipe3d_msaa[4]; \
    VkPipeline vk_pipe3d_inst_msaa[4]; \
    VkPipeline vk_pipe3d_skin_inst_msaa[4]; \
    VkPipeline vk_pipe_sky_msaa; \
    VkPipeline vk_pipe2d_hdr[4]; \
    VkPipeline vk_pipe3d_hdr[4]; \
    VkPipeline vk_pipe3d_inst_hdr[4]; \
    VkPipeline vk_pipe3d_skin_inst_hdr[4]; \
    VkPipeline vk_pipe_sky_hdr; \
    VkPipeline vk_pipe2d_msaa_hdr[4]; \
    VkPipeline vk_pipe3d_msaa_hdr[4]; \
    VkPipeline vk_pipe3d_inst_msaa_hdr[4]; \
    VkPipeline vk_pipe3d_skin_inst_msaa_hdr[4]; \
    VkPipeline vk_pipe_sky_msaa_hdr; \
    VkPipeline vk_pipe_shadow; \
    VkPipeline vk_pipe_shadow_inst; \
    VkPipeline vk_pipe_shadow_skin_inst; \
    VkSampler vk_samplers[30]; \
    VkSampler vk_shadow_sampler; \
    VkSampler vk_env_sampler; \
    VkBuffer vk_dummy_ubo; \
    VkDeviceMemory vk_dummy_ubo_mem; \
    VkBuffer vk_dummy_inst_buf; \
    VkDeviceMemory vk_dummy_inst_mem; \
    VkBuffer vk_dummy_bones_buf; \
    VkDeviceMemory vk_dummy_bones_mem; \
    float vk_pending_skin_bones[1024]; \
    uint32_t vk_pending_skin_count; \
    VkBuffer vk_fb_tb; \
    VkDeviceMemory vk_fb_tb_mem; \
    void *vk_fb_tb_ptr; \
    VkDeviceSize vk_fb_tb_cap; \
    size_t vk_fb_tb_count; \
    float *vk_pending_tangs; \
    size_t vk_pending_tang_count; \
    size_t vk_pending_tang_cap; \
    FLETCH_VK_TYPE(Ext3DUniforms) vk_ext3d; \
    FLETCH_VK_TYPE(EnvShadowUniforms) vk_shadow_vp1; \
    uint32_t vk_shadow_w; \
    uint32_t vk_shadow_h; \
    int32_t vk_shadow_csm; \
    uint32_t vk_shadow_cascade; \
    VkImage vk_dummy_shadow_img; \
    VkDeviceMemory vk_dummy_shadow_mem; \
    VkImageView vk_dummy_shadow_view; \
    VkImageView vk_bound_shadow_view; \
    VkImage vk_shadow_img; \
    VkDeviceMemory vk_shadow_mem; \
    VkImageView vk_shadow_view; \
    VkImageLayout vk_shadow_layout; \
    VkFramebuffer vk_shadow_fb; \
    uint32_t vk_shadow_size; \
    int32_t vk_shadow_active; \
    int32_t vk_shadow_pending_clear; \
    FLETCH_VK_TYPE(EnvShadowUniforms) vk_env3d; \
    uint32_t pbr_normal_slot; \
    uint32_t pbr_normal_gen; \
    uint32_t pbr_mr_slot; \
    uint32_t pbr_mr_gen; \
    uint32_t pbr_em_slot; \
    uint32_t pbr_em_gen; \
    uint32_t env_map_slot; \
    uint32_t env_map_gen; \
    VkDeviceSize staged_2d_vstart; \
    VkDeviceSize staged_2d_istart; \
    uint32_t staged_2d_vcount; \
    uint32_t staged_2d_icount; \
    FLETCH_VK_TYPE(DrawCmd) *staged_2d_cmds; \
    size_t staged_2d_cmd_len; \
    size_t staged_2d_cmd_cap; \
    int32_t cam2d_active; \
    float cam2d_tx; \
    float cam2d_ty; \
    float cam2d_ox; \
    float cam2d_oy; \
    float cam2d_zoom; \
    float cam2d_sin; \
    float cam2d_cos; \
    VkImage vk_color_img; \
    VkDeviceMemory vk_color_mem; \
    VkImageView vk_color_view; \
    VkImageLayout vk_color_layout; \
    uint32_t vk_color_w; \
    uint32_t vk_color_h; \
    VkImage vk_depth_img; \
    VkDeviceMemory vk_depth_mem; \
    VkImageView vk_depth_view; \
    VkFramebuffer vk_fb; \
    FletchVkTexSlot vk_white; \
    FletchVkTexSlot *vk_tex; \
    size_t vk_tex_len; \
    size_t vk_tex_cap; \
    uint32_t *vk_tex_free; \
    size_t vk_tex_free_len; \
    size_t vk_tex_free_cap; \
    FletchVkMeshSlot *vk_meshes; \
    size_t vk_mesh_len; \
    size_t vk_mesh_cap; \
    uint32_t *vk_mesh_free; \
    size_t vk_mesh_free_len; \
    size_t vk_mesh_free_cap; \
    FletchVkRtSlot *vk_rt; \
    size_t vk_rt_len; \
    size_t vk_rt_cap; \
    uint32_t *vk_rt_free; \
    size_t vk_rt_free_len; \
    size_t vk_rt_free_cap; \
    int32_t vk_rt_stack[4]; \
    int32_t vk_rt_depth; \
    shaderc_compiler_t vk_shaderc;
#else
#define FLETCH_VK_WINDOW_FIELDS
#endif

#elif defined(FLETCH_VK_IMPL)

#if FLETCH_HAVE_VULKAN
#if FLETCH_HAVE_VK_RENDER

static const char *const kFletchVkVs2D =
    "#version 450\n"
    "layout(location=0) in vec2 a_pos;\n"
    "layout(location=1) in vec2 a_uv;\n"
    "layout(location=2) in vec4 a_col;\n"
    "layout(push_constant) uniform PC { float vp_w; float vp_h; } pc;\n"
    "layout(location=0) out vec2 v_uv;\n"
    "layout(location=1) out vec4 v_col;\n"
    "void main() {\n"
    "    float nx = (a_pos.x / pc.vp_w) * 2.0 - 1.0;\n"
    "    float ny = (a_pos.y / pc.vp_h) * 2.0 - 1.0;\n"
    "    gl_Position = vec4(nx, ny, 0.0, 1.0);\n"
    "    v_uv = a_uv;\n"
    "    v_col = a_col;\n"
    "}\n";

static const char *const kFletchVkVs3D =
    "#version 450\n"
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec3 a_nrm;\n"
    "layout(location=2) in vec2 a_uv;\n"
    "layout(location=3) in vec4 a_col;\n"
    "layout(set=0, binding=0, std140) uniform U3D {\n"
    "    vec4 mvp_x; vec4 mvp_y; vec4 mvp_z; vec4 mvp_w;\n"
    "    vec4 camera_pos;\n"
    "    vec4 ambient;\n"
    "    vec4 mat_albedo;\n"
    "    vec4 mat_pbr;\n"
    "    vec4 mat_emissive;\n"
    "    vec4 l0_pk; vec4 l0_dr; vec4 l0_ci; vec4 l0_cp;\n"
    "    vec4 l1_pk; vec4 l1_dr; vec4 l1_ci; vec4 l1_cp;\n"
    "    vec4 l2_pk; vec4 l2_dr; vec4 l2_ci; vec4 l2_cp;\n"
    "    vec4 l3_pk; vec4 l3_dr; vec4 l3_ci; vec4 l3_cp;\n"
    "} u;\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params;\n"
    "    vec4 sky_zenith;\n"
    "    vec4 sky_horizon;\n"
    "    vec4 sky_ground;\n"
    "    vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=7, std140) uniform Ext3D {\n"
    "    vec4 pbr_ext;\n"
    "    vec4 sss_color_wrap;\n"
    "    vec4 fog_color_mode;\n"
    "    vec4 fog_params;\n"
    "    vec4 fog_height;\n"
    "    vec4 lvp1_x; vec4 lvp1_y; vec4 lvp1_z; vec4 lvp1_w;\n"
    "    vec4 csm_params;\n"
    "    vec4 extra_meta;\n"
    "    vec4 extra_lights[48];\n"
    "    vec4 sheen_color_rough;\n"
    "} ext;\n"
    "bool extIsActive() {\n"
    "    return ext.pbr_ext.x > 0.5 || ext.pbr_ext.y > 0.0 || ext.pbr_ext.w > 0.0 ||\n"
    "           (ext.sheen_color_rough.x + ext.sheen_color_rough.y + ext.sheen_color_rough.z) > 0.0 ||\n"
    "           ext.fog_color_mode.w > 0.5 || ext.extra_meta.x > 0.5 ||\n"
    "           ext.csm_params.x > 0.5 || ext.csm_params.z > 0.0;\n"
    "}\n"
    "layout(location=0) out vec2 v_uv;\n"
    "layout(location=1) out vec3 v_other;\n"
    "layout(location=2) out vec3 v_dir0;\n"
    "layout(location=3) out vec3 v_wpos;\n"
    "layout(location=4) out vec3 v_wnrm;\n"
    "layout(location=5) out vec3 v_base_rgb;\n"
    "layout(location=6) out float v_alpha;\n"
    "vec3 srgbToLin3(vec3 c) {\n"
    "    vec3 cl = clamp(c, 0.0, 1.0);\n"
    "    return mix(cl / 12.92, pow((cl + vec3(0.055)) / 1.055, vec3(2.4)), step(vec3(0.04045), cl));\n"
    "}\n"
    "vec3 evalLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float diffFactor, vec3 specTint, float shininess, float matSpec, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {\n"
    "    int kind = int(pk.w + 0.5);\n"
    "    if (kind == 0) return vec3(0.0);\n"
    "    vec3 lvec = vec3(0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        vec3 toL = pk.xyz - wpos;\n"
    "        float dist = length(toL);\n"
    "        if (dist <= 0.0001) return vec3(0.0);\n"
    "        lvec = toL / dist;\n"
    "        float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;\n"
    "        float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);\n"
    "        } else {\n"
    "            atten = dAtt;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return vec3(0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && matSpec > 0.0) {\n"
    "        vec3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        vec3 hn = (hl > 1e-8) ? (hv / hl) : vec3(0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * matSpec;\n"
    "    }\n"
    "    return (baseRgb * diffFactor * ndl + specTint * spec) * ci.xyz * (max(ci.w, 0.0) * atten);\n"
    "}\n"
    "void main() {\n"
    "    mat4 mvp = mat4(u.mvp_x, u.mvp_y, u.mvp_z, u.mvp_w);\n"
    "    vec4 clip = mvp * vec4(a_pos, 1.0);\n"
    "    clip.y = -clip.y;\n"
    "    gl_Position = clip;\n"
    "    v_uv = a_uv;\n"
    "    v_wpos = a_pos;\n"
    "    vec3 baseRgb = a_col.rgb * u.mat_albedo.rgb;\n"
    "    float baseA = a_col.a * u.mat_albedo.a;\n"
    "    float nl = length(a_nrm);\n"
    "    vec3 nn = (nl > 1e-8) ? (a_nrm / nl) : vec3(0.0);\n"
    "    v_wnrm = nn;\n"
    "    vec3 vd = u.camera_pos.xyz - a_pos;\n"
    "    float vl = length(vd);\n"
    "    vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0);\n"
    "    float metal = clamp(u.mat_pbr.x, 0.0, 1.0);\n"
    "    float sm = clamp(1.0 - u.mat_pbr.y, 0.0, 1.0);\n"
    "    float shininess = 4.0 + 124.0 * sm * sm;\n"
    "    float diffFactor = 1.0 - 0.5 * metal;\n"
    "    int vs_pbr_flags = int(u.camera_pos.w + 0.5);\n"
    "    if (vs_pbr_flags != 0 || extIsActive()) {\n"
    "        v_other = vec3(0.0);\n"
    "        v_dir0 = vec3(0.0);\n"
    "    } else {\n"
    "        bool vHdr = (u.l3_cp.w > 0.5);\n"
    "        vec3 vBase = vHdr ? srgbToLin3(baseRgb) : baseRgb;\n"
    "        vec3 vEm = vHdr ? srgbToLin3(u.mat_emissive.rgb) : u.mat_emissive.rgb;\n"
    "        vec3 specTint = vec3(1.0) + (vBase - vec3(1.0)) * metal;\n"
    "        vec3 other = vBase * (u.ambient.rgb * max(u.ambient.w, 0.0));\n"
    "        vec3 dir0 = evalLight(a_pos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l0_pk, u.l0_dr, u.l0_ci, u.l0_cp);\n"
    "        other += evalLight(a_pos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l1_pk, u.l1_dr, u.l1_ci, u.l1_cp);\n"
    "        other += evalLight(a_pos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l2_pk, u.l2_dr, u.l2_ci, u.l2_cp);\n"
    "        other += evalLight(a_pos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l3_pk, u.l3_dr, u.l3_ci, u.l3_cp);\n"
    "        other += vEm * max(u.mat_pbr.w, 0.0);\n"
    "        if (env.shadow_params.x < 0.5) {\n"
    "            vec3 sum = other + dir0;\n"
    "            float v_max = vHdr ? 65504.0 : 1.0;\n"
    "            v_other = (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) ? sum : clamp(sum, 0.0, v_max);\n"
    "            v_dir0 = vec3(0.0);\n"
    "        } else {\n"
    "            v_other = other;\n"
    "            v_dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    v_base_rgb = baseRgb;\n"
    "    v_alpha = clamp(baseA, 0.0, 1.0);\n"
    "}\n";

static const char *const kFletchVkVs3DInst =
    "#version 450\n"
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec3 a_nrm;\n"
    "layout(location=2) in vec2 a_uv;\n"
    "layout(location=3) in vec4 a_col;\n"
    "struct Inst { vec4 mx; vec4 my; vec4 mz; vec4 mw; vec4 tint; };\n"
    "layout(set=0, binding=0, std140) uniform U3D {\n"
    "    vec4 mvp_x; vec4 mvp_y; vec4 mvp_z; vec4 mvp_w;\n"
    "    vec4 camera_pos;\n"
    "    vec4 ambient;\n"
    "    vec4 mat_albedo;\n"
    "    vec4 mat_pbr;\n"
    "    vec4 mat_emissive;\n"
    "    vec4 l0_pk; vec4 l0_dr; vec4 l0_ci; vec4 l0_cp;\n"
    "    vec4 l1_pk; vec4 l1_dr; vec4 l1_ci; vec4 l1_cp;\n"
    "    vec4 l2_pk; vec4 l2_dr; vec4 l2_ci; vec4 l2_cp;\n"
    "    vec4 l3_pk; vec4 l3_dr; vec4 l3_ci; vec4 l3_cp;\n"
    "} u;\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params;\n"
    "    vec4 sky_zenith;\n"
    "    vec4 sky_horizon;\n"
    "    vec4 sky_ground;\n"
    "    vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=7, std140) uniform Ext3D {\n"
    "    vec4 pbr_ext;\n"
    "    vec4 sss_color_wrap;\n"
    "    vec4 fog_color_mode;\n"
    "    vec4 fog_params;\n"
    "    vec4 fog_height;\n"
    "    vec4 lvp1_x; vec4 lvp1_y; vec4 lvp1_z; vec4 lvp1_w;\n"
    "    vec4 csm_params;\n"
    "    vec4 extra_meta;\n"
    "    vec4 extra_lights[48];\n"
    "    vec4 sheen_color_rough;\n"
    "} ext;\n"
    "bool extIsActive() {\n"
    "    return ext.pbr_ext.x > 0.5 || ext.pbr_ext.y > 0.0 || ext.pbr_ext.w > 0.0 ||\n"
    "           (ext.sheen_color_rough.x + ext.sheen_color_rough.y + ext.sheen_color_rough.z) > 0.0 ||\n"
    "           ext.fog_color_mode.w > 0.5 || ext.extra_meta.x > 0.5 ||\n"
    "           ext.csm_params.x > 0.5 || ext.csm_params.z > 0.0;\n"
    "}\n"
    "layout(set=1, binding=2, std430) readonly buffer Insts { Inst items[]; } insts;\n"
    "layout(location=0) out vec2 v_uv;\n"
    "layout(location=1) out vec3 v_other;\n"
    "layout(location=2) out vec3 v_dir0;\n"
    "layout(location=3) out vec3 v_wpos;\n"
    "layout(location=4) out vec3 v_wnrm;\n"
    "layout(location=5) out vec3 v_base_rgb;\n"
    "layout(location=6) out float v_alpha;\n"
    "vec3 srgbToLin3(vec3 c) {\n"
    "    vec3 cl = clamp(c, 0.0, 1.0);\n"
    "    return mix(cl / 12.92, pow((cl + vec3(0.055)) / 1.055, vec3(2.4)), step(vec3(0.04045), cl));\n"
    "}\n"
    "vec3 evalLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float diffFactor, vec3 specTint, float shininess, float matSpec, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {\n"
    "    int kind = int(pk.w + 0.5);\n"
    "    if (kind == 0) return vec3(0.0);\n"
    "    vec3 lvec = vec3(0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        vec3 toL = pk.xyz - wpos;\n"
    "        float dist = length(toL);\n"
    "        if (dist <= 0.0001) return vec3(0.0);\n"
    "        lvec = toL / dist;\n"
    "        float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;\n"
    "        float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);\n"
    "        } else {\n"
    "            atten = dAtt;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return vec3(0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && matSpec > 0.0) {\n"
    "        vec3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        vec3 hn = (hl > 1e-8) ? (hv / hl) : vec3(0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * matSpec;\n"
    "    }\n"
    "    return (baseRgb * diffFactor * ndl + specTint * spec) * ci.xyz * (max(ci.w, 0.0) * atten);\n"
    "}\n"
    "void main() {\n"
    "    Inst ins = insts.items[gl_InstanceIndex];\n"
    "    mat4 mod = mat4(ins.mx, ins.my, ins.mz, ins.mw);\n"
    "    vec3 wpos = (mod * vec4(a_pos, 1.0)).xyz;\n"
    "    vec3 _c0 = ins.mx.xyz; vec3 _c1 = ins.my.xyz; vec3 _c2 = ins.mz.xyz;\n"
    "    vec3 _cof0 = cross(_c1, _c2); vec3 _cof1 = cross(_c2, _c0); vec3 _cof2 = cross(_c0, _c1);\n"
    "    float _det = dot(_c0, _cof0);\n"
    "    vec3 wn = _cof0 * a_nrm.x + _cof1 * a_nrm.y + _cof2 * a_nrm.z;\n"
    "    if (_det < 0.0) wn = -wn;\n"
    "    mat4 mvp = mat4(u.mvp_x, u.mvp_y, u.mvp_z, u.mvp_w);\n"
    "    vec4 clip = mvp * vec4(wpos, 1.0);\n"
    "    clip.y = -clip.y;\n"
    "    gl_Position = clip;\n"
    "    v_uv = a_uv;\n"
    "    v_wpos = wpos;\n"
    "    vec4 vcol = a_col * ins.tint;\n"
    "    vec3 baseRgb = vcol.rgb * u.mat_albedo.rgb;\n"
    "    float baseA = vcol.a * u.mat_albedo.a;\n"
    "    float nl = length(wn);\n"
    "    vec3 nn = (nl > 1e-8) ? (wn / nl) : vec3(0.0);\n"
    "    v_wnrm = nn;\n"
    "    vec3 vd = u.camera_pos.xyz - wpos;\n"
    "    float vl = length(vd);\n"
    "    vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0);\n"
    "    float metal = clamp(u.mat_pbr.x, 0.0, 1.0);\n"
    "    float sm = clamp(1.0 - u.mat_pbr.y, 0.0, 1.0);\n"
    "    float shininess = 4.0 + 124.0 * sm * sm;\n"
    "    float diffFactor = 1.0 - 0.5 * metal;\n"
    "    int vs_pbr_flags = int(u.camera_pos.w + 0.5);\n"
    "    if (vs_pbr_flags != 0 || extIsActive()) {\n"
    "        v_other = vec3(0.0);\n"
    "        v_dir0 = vec3(0.0);\n"
    "    } else {\n"
    "        bool vHdr = (u.l3_cp.w > 0.5);\n"
    "        vec3 vBase = vHdr ? srgbToLin3(baseRgb) : baseRgb;\n"
    "        vec3 vEm = vHdr ? srgbToLin3(u.mat_emissive.rgb) : u.mat_emissive.rgb;\n"
    "        vec3 specTint = vec3(1.0) + (vBase - vec3(1.0)) * metal;\n"
    "        vec3 other = vBase * (u.ambient.rgb * max(u.ambient.w, 0.0));\n"
    "        vec3 dir0 = evalLight(wpos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l0_pk, u.l0_dr, u.l0_ci, u.l0_cp);\n"
    "        other += evalLight(wpos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l1_pk, u.l1_dr, u.l1_ci, u.l1_cp);\n"
    "        other += evalLight(wpos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l2_pk, u.l2_dr, u.l2_ci, u.l2_cp);\n"
    "        other += evalLight(wpos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l3_pk, u.l3_dr, u.l3_ci, u.l3_cp);\n"
    "        other += vEm * max(u.mat_pbr.w, 0.0);\n"
    "        if (env.shadow_params.x < 0.5) {\n"
    "            vec3 sum = other + dir0;\n"
    "            float v_max = vHdr ? 65504.0 : 1.0;\n"
    "            v_other = (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) ? sum : clamp(sum, 0.0, v_max);\n"
    "            v_dir0 = vec3(0.0);\n"
    "        } else {\n"
    "            v_other = other;\n"
    "            v_dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    v_base_rgb = baseRgb;\n"
    "    v_alpha = clamp(baseA, 0.0, 1.0);\n"
    "}\n";

static const char *const kFletchVkVs3DSkinInst =
    "#version 450\n"
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec3 a_nrm;\n"
    "layout(location=2) in vec2 a_uv;\n"
    "layout(location=3) in vec4 a_col;\n"
    "layout(location=10) in uvec4 a_joints;\n"
    "layout(location=11) in vec4 a_weights;\n"
    "struct Inst { vec4 mx; vec4 my; vec4 mz; vec4 mw; vec4 tint; };\n"
    "layout(set=0, binding=0, std140) uniform U3D {\n"
    "    vec4 mvp_x; vec4 mvp_y; vec4 mvp_z; vec4 mvp_w;\n"
    "    vec4 camera_pos;\n"
    "    vec4 ambient;\n"
    "    vec4 mat_albedo;\n"
    "    vec4 mat_pbr;\n"
    "    vec4 mat_emissive;\n"
    "    vec4 l0_pk; vec4 l0_dr; vec4 l0_ci; vec4 l0_cp;\n"
    "    vec4 l1_pk; vec4 l1_dr; vec4 l1_ci; vec4 l1_cp;\n"
    "    vec4 l2_pk; vec4 l2_dr; vec4 l2_ci; vec4 l2_cp;\n"
    "    vec4 l3_pk; vec4 l3_dr; vec4 l3_ci; vec4 l3_cp;\n"
    "} u;\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params;\n"
    "    vec4 sky_zenith;\n"
    "    vec4 sky_horizon;\n"
    "    vec4 sky_ground;\n"
    "    vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=7, std140) uniform Ext3D {\n"
    "    vec4 pbr_ext;\n"
    "    vec4 sss_color_wrap;\n"
    "    vec4 fog_color_mode;\n"
    "    vec4 fog_params;\n"
    "    vec4 fog_height;\n"
    "    vec4 lvp1_x; vec4 lvp1_y; vec4 lvp1_z; vec4 lvp1_w;\n"
    "    vec4 csm_params;\n"
    "    vec4 extra_meta;\n"
    "    vec4 extra_lights[48];\n"
    "    vec4 sheen_color_rough;\n"
    "} ext;\n"
    "layout(set=1, binding=15, std140) uniform F3dSkinBones { vec4 bone_cols[256]; } f3d_bones;\n"
    "bool extIsActive() {\n"
    "    return ext.pbr_ext.x > 0.5 || ext.pbr_ext.y > 0.0 || ext.pbr_ext.w > 0.0 ||\n"
    "           (ext.sheen_color_rough.x + ext.sheen_color_rough.y + ext.sheen_color_rough.z) > 0.0 ||\n"
    "           ext.fog_color_mode.w > 0.5 || ext.extra_meta.x > 0.5 ||\n"
    "           ext.csm_params.x > 0.5 || ext.csm_params.z > 0.0;\n"
    "}\n"
    "layout(set=1, binding=2, std430) readonly buffer Insts { Inst items[]; } insts;\n"
    "layout(location=0) out vec2 v_uv;\n"
    "layout(location=1) out vec3 v_other;\n"
    "layout(location=2) out vec3 v_dir0;\n"
    "layout(location=3) out vec3 v_wpos;\n"
    "layout(location=4) out vec3 v_wnrm;\n"
    "layout(location=5) out vec3 v_base_rgb;\n"
    "layout(location=6) out float v_alpha;\n"
    "vec3 srgbToLin3(vec3 c) {\n"
    "    vec3 cl = clamp(c, 0.0, 1.0);\n"
    "    return mix(cl / 12.92, pow((cl + vec3(0.055)) / 1.055, vec3(2.4)), step(vec3(0.04045), cl));\n"
    "}\n"
    "vec3 evalLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float diffFactor, vec3 specTint, float shininess, float matSpec, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {\n"
    "    int kind = int(pk.w + 0.5);\n"
    "    if (kind == 0) return vec3(0.0);\n"
    "    vec3 lvec = vec3(0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        vec3 toL = pk.xyz - wpos;\n"
    "        float dist = length(toL);\n"
    "        if (dist <= 0.0001) return vec3(0.0);\n"
    "        lvec = toL / dist;\n"
    "        float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;\n"
    "        float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);\n"
    "        } else {\n"
    "            atten = dAtt;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return vec3(0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && matSpec > 0.0) {\n"
    "        vec3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        vec3 hn = (hl > 1e-8) ? (hv / hl) : vec3(0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * matSpec;\n"
    "    }\n"
    "    return (baseRgb * diffFactor * ndl + specTint * spec) * ci.xyz * (max(ci.w, 0.0) * atten);\n"
    "}\n"
    "void main() {\n"
    "    vec3 lp = a_pos; vec3 ln = a_nrm;\n"
    "    float _wsum = a_weights.x + a_weights.y + a_weights.z + a_weights.w;\n"
    "    if (_wsum > 1e-6) {\n"
    "        uint _j0 = min(a_joints.x, 63u) * 4u; uint _j1 = min(a_joints.y, 63u) * 4u;\n"
    "        uint _j2 = min(a_joints.z, 63u) * 4u; uint _j3 = min(a_joints.w, 63u) * 4u;\n"
    "        vec3 _c0 = f3d_bones.bone_cols[_j0].xyz * a_weights.x + f3d_bones.bone_cols[_j1].xyz * a_weights.y + f3d_bones.bone_cols[_j2].xyz * a_weights.z + f3d_bones.bone_cols[_j3].xyz * a_weights.w;\n"
    "        vec3 _c1 = f3d_bones.bone_cols[_j0+1u].xyz * a_weights.x + f3d_bones.bone_cols[_j1+1u].xyz * a_weights.y + f3d_bones.bone_cols[_j2+1u].xyz * a_weights.z + f3d_bones.bone_cols[_j3+1u].xyz * a_weights.w;\n"
    "        vec3 _c2 = f3d_bones.bone_cols[_j0+2u].xyz * a_weights.x + f3d_bones.bone_cols[_j1+2u].xyz * a_weights.y + f3d_bones.bone_cols[_j2+2u].xyz * a_weights.z + f3d_bones.bone_cols[_j3+2u].xyz * a_weights.w;\n"
    "        vec3 _c3 = f3d_bones.bone_cols[_j0+3u].xyz * a_weights.x + f3d_bones.bone_cols[_j1+3u].xyz * a_weights.y + f3d_bones.bone_cols[_j2+3u].xyz * a_weights.z + f3d_bones.bone_cols[_j3+3u].xyz * a_weights.w;\n"
    "        lp = _c0 * lp.x + _c1 * lp.y + _c2 * lp.z + _c3;\n"
    "        vec3 _cof0 = cross(_c1, _c2); vec3 _cof1 = cross(_c2, _c0); vec3 _cof2 = cross(_c0, _c1); float _det = dot(_c0, _cof0);\n"
    "        vec3 _sn = _cof0 * ln.x + _cof1 * ln.y + _cof2 * ln.z; if (_det < 0.0) _sn = -_sn; float _snl = length(_sn); if (_snl > 1e-6) ln = _sn / _snl;\n"
    "    }\n"
    "    Inst ins = insts.items[gl_InstanceIndex];\n"
    "    mat4 mod = mat4(ins.mx, ins.my, ins.mz, ins.mw);\n"
    "    vec3 wpos = (mod * vec4(lp, 1.0)).xyz;\n"
    "    vec3 _mc0 = ins.mx.xyz; vec3 _mc1 = ins.my.xyz; vec3 _mc2 = ins.mz.xyz;\n"
    "    vec3 _mcof0 = cross(_mc1, _mc2); vec3 _mcof1 = cross(_mc2, _mc0); vec3 _mcof2 = cross(_mc0, _mc1);\n"
    "    float _mdet = dot(_mc0, _mcof0);\n"
    "    vec3 wn = _mcof0 * ln.x + _mcof1 * ln.y + _mcof2 * ln.z;\n"
    "    if (_mdet < 0.0) wn = -wn;\n"
    "    mat4 mvp = mat4(u.mvp_x, u.mvp_y, u.mvp_z, u.mvp_w);\n"
    "    vec4 clip = mvp * vec4(wpos, 1.0);\n"
    "    clip.y = -clip.y;\n"
    "    gl_Position = clip;\n"
    "    v_uv = a_uv;\n"
    "    v_wpos = wpos;\n"
    "    vec4 vcol = a_col * ins.tint;\n"
    "    vec3 baseRgb = vcol.rgb * u.mat_albedo.rgb;\n"
    "    float baseA = vcol.a * u.mat_albedo.a;\n"
    "    float nl = length(wn);\n"
    "    vec3 nn = (nl > 1e-8) ? (wn / nl) : vec3(0.0);\n"
    "    v_wnrm = nn;\n"
    "    vec3 vd = u.camera_pos.xyz - wpos;\n"
    "    float vl = length(vd);\n"
    "    vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0);\n"
    "    float metal = clamp(u.mat_pbr.x, 0.0, 1.0);\n"
    "    float sm = clamp(1.0 - u.mat_pbr.y, 0.0, 1.0);\n"
    "    float shininess = 4.0 + 124.0 * sm * sm;\n"
    "    float diffFactor = 1.0 - 0.5 * metal;\n"
    "    int vs_pbr_flags = int(u.camera_pos.w + 0.5);\n"
    "    if (vs_pbr_flags != 0 || extIsActive()) {\n"
    "        v_other = vec3(0.0);\n"
    "        v_dir0 = vec3(0.0);\n"
    "    } else {\n"
    "        bool vHdr = (u.l3_cp.w > 0.5);\n"
    "        vec3 vBase = vHdr ? srgbToLin3(baseRgb) : baseRgb;\n"
    "        vec3 vEm = vHdr ? srgbToLin3(u.mat_emissive.rgb) : u.mat_emissive.rgb;\n"
    "        vec3 specTint = vec3(1.0) + (vBase - vec3(1.0)) * metal;\n"
    "        vec3 other = vBase * (u.ambient.rgb * max(u.ambient.w, 0.0));\n"
    "        vec3 dir0 = evalLight(wpos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l0_pk, u.l0_dr, u.l0_ci, u.l0_cp);\n"
    "        other += evalLight(wpos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l1_pk, u.l1_dr, u.l1_ci, u.l1_cp);\n"
    "        other += evalLight(wpos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l2_pk, u.l2_dr, u.l2_ci, u.l2_cp);\n"
    "        other += evalLight(wpos, nn, vdir, vBase, diffFactor, specTint, shininess, u.mat_pbr.z, u.l3_pk, u.l3_dr, u.l3_ci, u.l3_cp);\n"
    "        other += vEm * max(u.mat_pbr.w, 0.0);\n"
    "        if (env.shadow_params.x < 0.5) {\n"
    "            vec3 sum = other + dir0;\n"
    "            float v_max = vHdr ? 65504.0 : 1.0;\n"
    "            v_other = (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) ? sum : clamp(sum, 0.0, v_max);\n"
    "            v_dir0 = vec3(0.0);\n"
    "        } else {\n"
    "            v_other = other;\n"
    "            v_dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    v_base_rgb = baseRgb;\n"
    "    v_alpha = clamp(baseA, 0.0, 1.0);\n"
    "}\n";

static const char *const kFletchVkFs3D =
    "#version 450\n"
    "layout(set=0, binding=0, std140) uniform U3D {\n"
    "    vec4 mvp_x; vec4 mvp_y; vec4 mvp_z; vec4 mvp_w;\n"
    "    vec4 camera_pos;\n"
    "    vec4 ambient;\n"
    "    vec4 mat_albedo;\n"
    "    vec4 mat_pbr;\n"
    "    vec4 mat_emissive;\n"
    "    vec4 l0_pk; vec4 l0_dr; vec4 l0_ci; vec4 l0_cp;\n"
    "    vec4 l1_pk; vec4 l1_dr; vec4 l1_ci; vec4 l1_cp;\n"
    "    vec4 l2_pk; vec4 l2_dr; vec4 l2_ci; vec4 l2_cp;\n"
    "    vec4 l3_pk; vec4 l3_dr; vec4 l3_ci; vec4 l3_cp;\n"
    "} u;\n"
    "layout(set=0, binding=1) uniform sampler2D u_tex;\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params;\n"
    "    vec4 sky_zenith;\n"
    "    vec4 sky_horizon;\n"
    "    vec4 sky_ground;\n"
    "    vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=1) uniform sampler2D u_shadow;\n"
    "layout(set=1, binding=4) uniform sampler2D u_normal_tex;\n"
    "layout(set=1, binding=5) uniform sampler2D u_mr_tex;\n"
    "layout(set=1, binding=6) uniform sampler2D u_em_tex;\n"
    "layout(set=1, binding=14) uniform sampler2D u_env_tex;\n"
    "layout(set=1, binding=7, std140) uniform Ext3D {\n"
    "    vec4 pbr_ext;\n"
    "    vec4 sss_color_wrap;\n"
    "    vec4 fog_color_mode;\n"
    "    vec4 fog_params;\n"
    "    vec4 fog_height;\n"
    "    vec4 lvp1_x; vec4 lvp1_y; vec4 lvp1_z; vec4 lvp1_w;\n"
    "    vec4 csm_params;\n"
    "    vec4 extra_meta;\n"
    "    vec4 extra_lights[48];\n"
    "    vec4 sheen_color_rough;\n"
    "} ext;\n"
    "bool extIsActive() {\n"
    "    return ext.pbr_ext.x > 0.5 || ext.pbr_ext.y > 0.0 || ext.pbr_ext.w > 0.0 ||\n"
    "           (ext.sheen_color_rough.x + ext.sheen_color_rough.y + ext.sheen_color_rough.z) > 0.0 ||\n"
    "           ext.fog_color_mode.w > 0.5 || ext.extra_meta.x > 0.5 ||\n"
    "           ext.csm_params.x > 0.5 || ext.csm_params.z > 0.0;\n"
    "}\n"
    "layout(location=0) in vec2 v_uv;\n"
    "layout(location=1) in vec3 v_other;\n"
    "layout(location=2) in vec3 v_dir0;\n"
    "layout(location=3) in vec3 v_wpos;\n"
    "layout(location=4) in vec3 v_wnrm;\n"
    "layout(location=5) in vec3 v_base_rgb;\n"
    "layout(location=6) in float v_alpha;\n"
    "layout(location=0) out vec4 o_col;\n"
    "vec3 evalLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float diffFactor, vec3 specTint, float shininess, float matSpec, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {\n"
    "    int kind = int(pk.w + 0.5);\n"
    "    if (kind == 0) return vec3(0.0);\n"
    "    vec3 lvec = vec3(0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        vec3 toL = pk.xyz - wpos;\n"
    "        float dist = length(toL);\n"
    "        if (dist <= 0.0001) return vec3(0.0);\n"
    "        lvec = toL / dist;\n"
    "        float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;\n"
    "        float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);\n"
    "        } else {\n"
    "            atten = dAtt;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return vec3(0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && matSpec > 0.0) {\n"
    "        vec3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        vec3 hn = (hl > 1e-8) ? (hv / hl) : vec3(0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * matSpec;\n"
    "    }\n"
    "    return (baseRgb * diffFactor * ndl + specTint * spec) * ci.xyz * (max(ci.w, 0.0) * atten);\n"
    "}\n"
    "vec3 evalSky(vec3 dir, float max_rgb) {\n"
    "    float dl = length(dir);\n"
    "    vec3 d = (dl > 1e-8) ? (dir / dl) : vec3(0.0);\n"
    "    float up = clamp(d.y, 0.0, 1.0);\n"
    "    float dn = clamp(-d.y, 0.0, 1.0);\n"
    "    float mid = 1.0 - up - dn;\n"
    "    // Skybox3D channels evaluate as direct [0, 1] radiance matching eval_sky_rgb and fog.sky_blend == 1.0.\n"
    "    vec3 col = env.sky_horizon.xyz * mid + env.sky_zenith.xyz * up + env.sky_ground.xyz * dn;\n"
    "    float sg = env.sun_dir_ibl.w;\n"
    "    if (sg > 0.0) {\n"
    "        float sl = length(env.sun_dir_ibl.xyz);\n"
    "        vec3 sd_v = (sl > 1e-8) ? (env.sun_dir_ibl.xyz / sl) : vec3(0.0, 1.0, 0.0);\n"
    "        float sd = max(dot(d, sd_v), 0.0);\n"
    "        float g2 = sd * sd; float g8 = g2 * g2 * g2 * g2; float g32 = g8 * g8 * g8 * g8;\n"
    "        col += vec3(1.0, 0.96, 0.85) * (g32 * sg);\n"
    "    }\n"
    "    return clamp(col, 0.0, max_rgb);\n"
    "}\n"
    "vec3 sampleEnvEquirect(vec3 dir, float rough, float max_rgb) {\n"
    "    float dl = length(dir);\n"
    "    vec3 d = (dl > 1e-8) ? (dir / dl) : vec3(0.0, 1.0, 0.0);\n"
    "    float u = atan(d.z, d.x) * 0.15915494 + 0.5;\n"
    "    u = u - floor(u);\n"
    "    float v = acos(clamp(d.y, -1.0, 1.0)) * 0.31830989;\n"
    "    float mips = float(textureQueryLevels(u_env_tex));\n"
    "    float lod = clamp(rough, 0.0, 1.0) * max(mips - 1.0, 0.0);\n"
    "    return clamp(textureLod(u_env_tex, vec2(u, v), lod).rgb, 0.0, max_rgb);\n"
    "}\n"
    "vec3 srgbToLin3(vec3 c) {\n"
    "    vec3 cl = clamp(c, 0.0, 1.0);\n"
    "    return mix(cl / 12.92, pow((cl + vec3(0.055)) / 1.055, vec3(2.4)), step(vec3(0.04045), cl));\n"
    "}\n"
    "float ggxNdf(float ndh, float a2) {\n"
    "    float d = ndh * ndh * (a2 - 1.0) + 1.0;\n"
    "    return a2 / max(3.14159265 * d * d, 1e-6);\n"
    "}\n"
    "float smithGgx(float ndv, float ndl, float k) {\n"
    "    return (ndv / max(ndv * (1.0 - k) + k, 1e-6)) * (ndl / max(ndl * (1.0 - k) + k, 1e-6));\n"
    "}\n"
    "vec3 evalGgxLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float metal, float rough, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {\n"
    "    int kind = int(pk.w + 0.5);\n"
    "    if (kind == 0) return vec3(0.0);\n"
    "    vec3 lvec = vec3(0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        vec3 toL = pk.xyz - wpos;\n"
    "        float dist = length(toL);\n"
    "        if (dist <= 0.0001) return vec3(0.0);\n"
    "        lvec = toL / dist;\n"
    "        float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;\n"
    "        float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);\n"
    "        } else {\n"
    "            atten = dAtt;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return vec3(0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float ndv = max(dot(nn, vdir), 0.001);\n"
    "    float r = clamp(rough, 0.04, 1.0);\n"
    "    float alpha = r * r;\n"
    "    float a2 = alpha * alpha;\n"
    "    float k = ((r + 1.0) * (r + 1.0)) * 0.125;\n"
    "    float specScale = clamp(ext.extra_meta.y, 0.0, 2.0);\n"
    "    vec3 f0 = mix(vec3(0.04 * specScale), baseRgb, metal);\n"
    "    vec3 diff = vec3(0.0);\n"
    "    vec3 spec = vec3(0.0);\n"
    "    if (ndl > 0.0) {\n"
    "        vec3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        vec3 hn = (hl > 1e-8) ? (hv / hl) : nn;\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        float vdh = max(dot(vdir, hn), 0.0);\n"
    "        float om = 1.0 - vdh;\n"
    "        float om2 = om * om;\n"
    "        vec3 f = f0 + (vec3(1.0) - f0) * (om2 * om2 * om);\n"
    "        float d = ggxNdf(ndh, a2);\n"
    "        float g = smithGgx(ndv, ndl, k);\n"
    "        float denom = max(4.0 * ndv * ndl, 1e-4);\n"
    "        spec = (d * g * f) / denom * ndl;\n"
    "        vec3 kd = (vec3(1.0) - f) * (1.0 - metal);\n"
    "        diff = kd * baseRgb * ndl;\n"
    "        if (ext.pbr_ext.y > 0.0) {\n"
    "            float cr = clamp(ext.pbr_ext.z, 0.04, 1.0);\n"
    "            float ca2 = (cr * cr) * (cr * cr);\n"
    "            float ck = ((cr + 1.0) * (cr + 1.0)) * 0.125;\n"
    "            float cf = (0.04 + 0.96 * (om2 * om2 * om)) * clamp(ext.pbr_ext.y, 0.0, 1.0);\n"
    "            float cd = ggxNdf(ndh, ca2);\n"
    "            float cg = smithGgx(ndv, ndl, ck);\n"
    "            float cs = (cd * cg * cf) / denom * ndl;\n"
    "            spec = spec * (1.0 - cf * 0.5) + vec3(cs);\n"
    "        }\n"
    "        vec3 shCol = max(ext.sheen_color_rough.xyz, vec3(0.0)) * (1.0 - metal);\n"
    "        if ((shCol.x + shCol.y + shCol.z) > 0.0) {\n"
    "            float sr = clamp(ext.sheen_color_rough.w, 0.05, 1.0);\n"
    "            float shMax = clamp(max(shCol.x, max(shCol.y, shCol.z)), 0.0, 1.0);\n"
    "            float eV = clamp(0.05 + 0.45 * (1.0 - ndv) * (1.0 - ndv) + 0.20 * sr, 0.0, 0.65);\n"
    "            float eL = clamp(0.05 + 0.45 * (1.0 - ndl) * (1.0 - ndl) + 0.20 * sr, 0.0, 0.65);\n"
    "            diff *= (1.0 - shMax * max(eV, eL));\n"
    "            float invR = 1.0 / (sr * sr);\n"
    "            float sin2h = max(1.0 - ndh * ndh, 0.0078125);\n"
    "            float dCh = (2.0 + invR) * pow(sin2h, invR * 0.5) * 0.15915494;\n"
    "            float vSh = 1.0 / max(4.0 * (ndl + ndv - ndl * ndv), 1e-4);\n"
    "            spec += shCol * (dCh * vSh * ndl);\n"
    "        }\n"
    "    }\n"
    "    vec3 sss = vec3(0.0);\n"
    "    if (ext.pbr_ext.w > 0.0) {\n"
    "        float wrap = clamp(ext.sss_color_wrap.w, 0.0, 1.0);\n"
    "        float wndl = clamp((dot(nn, lvec) + wrap) / (1.0 + wrap), 0.0, 1.0);\n"
    "        float back = max(dot(vdir, -lvec), 0.0);\n"
    "        float sa = (wndl * 0.5 + back * back * 0.5) * clamp(ext.pbr_ext.w, 0.0, 2.0) * (1.0 - metal);\n"
    "        sss = srgbToLin3(ext.sss_color_wrap.xyz) * baseRgb * sa;\n"
    "    }\n"
    "    return (diff + spec + sss) * ci.xyz * (max(ci.w, 0.0) * atten);\n"
    "}\n"
    "vec2 vogel(int i, int total, float rot) {\n"
    "    float r = sqrt((float(i) + 0.5) / float(total));\n"
    "    float th = float(i) * 2.39996323 + rot;\n"
    "    return vec2(cos(th) * r, sin(th) * r);\n"
    "}\n"
    "vec3 applyFog(vec3 col, vec3 wpos, vec3 camPos, float maxRgb, bool linCol) {\n"
    "    float mode = ext.fog_color_mode.w;\n"
    "    if (mode < 0.5 || ext.fog_height.z <= 0.0) return col;\n"
    "    float dist = length(wpos - camPos);\n"
    "    float fd = 0.0;\n"
    "    if (mode < 1.5) {\n"
    "        fd = clamp((dist - ext.fog_params.x) / max(ext.fog_params.y - ext.fog_params.x, 0.0001), 0.0, 1.0);\n"
    "    } else if (mode < 2.5) {\n"
    "        fd = clamp(1.0 - exp(-ext.fog_params.z * dist), 0.0, 1.0);\n"
    "    } else {\n"
    "        float d = ext.fog_params.z * dist;\n"
    "        fd = clamp(1.0 - exp(-(d * d)), 0.0, 1.0);\n"
    "    }\n"
    "    float fh = 0.0;\n"
    "    if (ext.fog_height.y > 0.0 && ext.fog_params.w > 0.0) {\n"
    "        float dy = max(wpos.y - ext.fog_height.x, 0.0);\n"
    "        fh = clamp(exp(-dy * ext.fog_params.w) * ext.fog_height.y * (1.0 - exp(-dist * 0.08)), 0.0, 1.0);\n"
    "    }\n"
    "    float ff = clamp(max(fd, fh), 0.0, ext.fog_height.z);\n"
    "    vec3 fcol = linCol ? srgbToLin3(ext.fog_color_mode.xyz) : ext.fog_color_mode.xyz;\n"
    "    // Skybox3D channels evaluate as direct [0, 1] radiance so fog.sky_blend == 1.0 matches draw_skybox_3d seamlessly.\n"
    "    if (ext.fog_height.w > 0.0) {\n"
    "        fcol = mix(fcol, evalSky(wpos - camPos, maxRgb), ext.fog_height.w);\n"
    "    }\n"
    "    return mix(col, fcol, ff);\n"
    "}\n"
    "void main() {\n"
    "    float sh = 1.0;\n"
    "    if (env.shadow_params.x > 0.5) {\n"
    "        bool useCsm = ext.csm_params.x > 0.5;\n"
    "        float camDist = length(v_wpos - u.camera_pos.xyz);\n"
    "        bool useC1 = useCsm && (camDist > ext.csm_params.y);\n"
    "        mat4 lvp = useC1 ? mat4(ext.lvp1_x, ext.lvp1_y, ext.lvp1_z, ext.lvp1_w) : mat4(env.lvp_x, env.lvp_y, env.lvp_z, env.lvp_w);\n"
    "        vec4 lc = lvp * vec4(v_wpos, 1.0);\n"
    "        if (lc.w > 1e-6) {\n"
    "            vec3 ndc = lc.xyz / lc.w;\n"
    "            float uxLoc = ndc.x * 0.5 + 0.5;\n"
    "            float uvy = 0.5 - ndc.y * 0.5;\n"
    "            if (ndc.z >= 0.0 && ndc.z <= 1.0 && uxLoc >= 0.0 && uxLoc <= 1.0 && uvy >= 0.0 && uvy <= 1.0) {\n"
    "                float uOff = useCsm ? (useC1 ? 0.5 : 0.0) : 0.0;\n"
    "                float uScale = useCsm ? 0.5 : 1.0;\n"
    "                float invSz = env.shadow_params.w;\n"
    "                float halfTx = useCsm ? (0.25 * invSz) : (0.5 * invSz);\n"
    "                float uMin = useCsm ? (useC1 ? (0.5 + halfTx) : halfTx) : halfTx;\n"
    "                float uMax = useCsm ? (useC1 ? (1.0 - halfTx) : (0.5 - halfTx)) : (1.0 - halfTx);\n"
    "                float bias = useC1 ? ext.csm_params.w : env.shadow_params.y;\n"
    "                float sh_nl = length(v_wnrm);\n"
    "                vec3 sh_n = (sh_nl > 1e-8) ? (v_wnrm / sh_nl) : vec3(0.0, 1.0, 0.0);\n"
    "                float sh_ll = length(u.l0_dr.xyz);\n"
    "                vec3 sh_l = (sh_ll > 1e-8) ? (u.l0_dr.xyz / sh_ll) : vec3(0.0, 1.0, 0.0);\n"
    "                float sh_ndl = clamp(dot(sh_n, sh_l), 0.0, 1.0);\n"
    "                float sh_tan = min(sqrt(max(1.0 - sh_ndl * sh_ndl, 0.0)) / max(sh_ndl, 0.22), 3.0);\n"
    "                float slope_bias = bias * (1.0 + 2.2 * (1.0 - sh_ndl));\n"
    "                float pcss = ext.csm_params.z;\n"
    "                if (pcss > 0.0) {\n"
    "                    float rot = fract(sin(dot(v_wpos.xyz, vec3(12.9898, 37.719, 78.233))) * 43758.5453) * 6.2831853;\n"
    "                    float sr = pcss * invSz;\n"
    "                    float blkSum = 0.0;\n"
    "                    float blkCnt = 0.0;\n"
    "                    for (int bi = 0; bi < 8; bi++) {\n"
    "                        vec2 off = vogel(bi, 8, rot);\n"
    "                        float sb = slope_bias + length(off) * sr * sh_tan * 1.6;\n"
    "                        float su = clamp(uxLoc * uScale + uOff + off.x * sr * uScale, uMin, uMax);\n"
    "                        float sv = clamp(uvy + off.y * sr, 0.0, 1.0);\n"
    "                        float md = texture(u_shadow, vec2(su, sv)).r;\n"
    "                        if (ndc.z - sb > md) { blkSum += md; blkCnt += 1.0; }\n"
    "                    }\n"
    "                    if (blkCnt > 0.0) {\n"
    "                        float avg = blkSum / blkCnt;\n"
    "                        float pen = clamp((ndc.z - avg) / max(avg, 0.02), 0.15, 1.5) * sr;\n"
    "                        float occ = 0.0;\n"
    "                        for (int pi = 0; pi < 16; pi++) {\n"
    "                            vec2 off = vogel(pi, 16, rot);\n"
    "                            float sb = slope_bias + length(off) * pen * sh_tan * 1.6;\n"
    "                            float su = clamp(uxLoc * uScale + uOff + off.x * pen * uScale, uMin, uMax);\n"
    "                            float sv = clamp(uvy + off.y * pen, 0.0, 1.0);\n"
    "                            float md = texture(u_shadow, vec2(su, sv)).r;\n"
    "                            if (ndc.z - sb > md) occ += 1.0;\n"
    "                        }\n"
    "                        sh = 1.0 - (occ / 16.0) * env.shadow_params.z;\n"
    "                    }\n"
    "                } else {\n"
    "                    float occ = 0.0;\n"
    "                    for (int dy = -1; dy <= 1; dy++) {\n"
    "                        for (int dx = -1; dx <= 1; dx++) {\n"
    "                            float su = clamp(uxLoc * uScale + uOff + float(dx) * invSz * uScale, uMin, uMax);\n"
    "                            float sv = clamp(uvy + float(dy) * invSz, 0.0, 1.0);\n"
    "                            float md = texture(u_shadow, vec2(su, sv)).r;\n"
    "                            if (ndc.z - slope_bias > md) occ += 1.0;\n"
    "                        }\n"
    "                    }\n"
    "                    sh = 1.0 - (occ / 9.0) * env.shadow_params.z;\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "    bool hdrOn = (u.l3_cp.w > 0.5);\n"
    "    float max_rgb = hdrOn ? 65504.0 : 1.0;\n"
    "    int pbr_flags = int(u.camera_pos.w + 0.5);\n"
    "    bool useExt = extIsActive();\n"
    "    bool ggxOn = (ext.pbr_ext.x > 0.5 || ext.pbr_ext.y > 0.0 || ext.pbr_ext.w > 0.0 || (ext.sheen_color_rough.x + ext.sheen_color_rough.y + ext.sheen_color_rough.z) > 0.0);\n"
    "    bool linCol = ggxOn || hdrOn;\n"
    "    if (pbr_flags != 0 || useExt) {\n"
    "        vec4 alb = texture(u_tex, v_uv);\n"
    "        vec3 base_rgb = (linCol ? srgbToLin3(v_base_rgb) : v_base_rgb) * alb.rgb;\n"
    "        float nlen = length(v_wnrm);\n"
    "        vec3 nn = (nlen > 1e-8) ? (v_wnrm / nlen) : vec3(0.0, 1.0, 0.0);\n"
    "        if ((pbr_flags & 1) != 0) {\n"
    "            vec3 dp1 = dFdx(v_wpos);\n"
    "            vec3 dp2 = dFdy(v_wpos);\n"
    "            vec2 duv1 = dFdx(v_uv);\n"
    "            vec2 duv2 = dFdy(v_uv);\n"
    "            float det = duv1.x * duv2.y - duv2.x * duv1.y;\n"
    "            vec3 t = vec3(0.0);\n"
    "            vec3 b = vec3(0.0);\n"
    "            if (abs(det) > 1e-8) {\n"
    "                float inv_d = 1.0 / det;\n"
    "                vec3 tr = (dp1 * duv2.y - dp2 * duv1.y) * inv_d;\n"
    "                vec3 br = (dp2 * duv1.x - dp1 * duv2.x) * inv_d;\n"
    "                t = tr - nn * dot(nn, tr);\n"
    "                b = br - nn * dot(nn, br);\n"
    "                float tl = length(t);\n"
    "                float bl = length(b);\n"
    "                t = (tl > 1e-8) ? (t / tl) : vec3(0.0);\n"
    "                b = (bl > 1e-8) ? (b / bl) : vec3(0.0);\n"
    "            }\n"
    "            if (dot(t, t) <= 1e-8 || dot(b, b) <= 1e-8) {\n"
    "                vec3 up = (abs(nn.y) < 0.999) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);\n"
    "                t = normalize(cross(up, nn));\n"
    "                b = cross(nn, t);\n"
    "            }\n"
    "            vec3 nm = texture(u_normal_tex, v_uv).rgb * 2.0 - 1.0;\n"
    "            nm.xy *= u.mat_emissive.w;\n"
    "            float ml = length(nm);\n"
    "            nm = (ml > 1e-8) ? (nm / ml) : vec3(0.0, 0.0, 1.0);\n"
    "            vec3 pn = t * nm.x + b * nm.y + nn * nm.z;\n"
    "            float pl = length(pn);\n"
    "            if (pl > 1e-8) nn = pn / pl;\n"
    "        }\n"
    "        float eff_metal = clamp(u.mat_pbr.x, 0.0, 1.0);\n"
    "        float eff_rough = clamp(u.mat_pbr.y, 0.04, 1.0);\n"
    "        float ao = 1.0;\n"
    "        if ((pbr_flags & 2) != 0) {\n"
    "            vec3 mr = texture(u_mr_tex, v_uv).rgb;\n"
    "            if ((pbr_flags & 8) != 0) {\n"
    "                ao = 1.0 + (mr.r - 1.0) * clamp(u.l3_cp.z, 0.0, 1.0);\n"
    "            }\n"
    "            eff_rough = clamp(u.mat_pbr.y * mr.g, 0.04, 1.0);\n"
    "            eff_metal = clamp(u.mat_pbr.x * mr.b, 0.0, 1.0);\n"
    "        }\n"
    "        float sm = clamp(1.0 - eff_rough, 0.0, 1.0);\n"
    "        float shininess = 4.0 + 124.0 * sm * sm;\n"
    "        float diff_f = 1.0 - 0.5 * eff_metal;\n"
    "        vec3 spec_tint = vec3(1.0) + (base_rgb - vec3(1.0)) * eff_metal;\n"
    "        vec3 vd = u.camera_pos.xyz - v_wpos;\n"
    "        float vl = length(vd);\n"
    "        vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0, 0.0, 1.0);\n"
    "        vec3 lit = base_rgb * (u.ambient.rgb * max(u.ambient.w, 0.0) * ao);\n"
    "        if (ggxOn) {\n"
    "            lit += evalGgxLight(v_wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u.l0_pk, u.l0_dr, u.l0_ci, u.l0_cp) * sh;\n"
    "            lit += evalGgxLight(v_wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u.l1_pk, u.l1_dr, u.l1_ci, u.l1_cp);\n"
    "            lit += evalGgxLight(v_wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u.l2_pk, u.l2_dr, u.l2_ci, u.l2_cp);\n"
    "            lit += evalGgxLight(v_wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u.l3_pk, u.l3_dr, u.l3_ci, u.l3_cp);\n"
    "        } else {\n"
    "            lit += evalLight(v_wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l0_pk, u.l0_dr, u.l0_ci, u.l0_cp) * sh;\n"
    "            lit += evalLight(v_wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l1_pk, u.l1_dr, u.l1_ci, u.l1_cp);\n"
    "            lit += evalLight(v_wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l2_pk, u.l2_dr, u.l2_ci, u.l2_cp);\n"
    "            lit += evalLight(v_wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l3_pk, u.l3_dr, u.l3_ci, u.l3_cp);\n"
    "        }\n"
    "        int extraN = int(ext.extra_meta.x + 0.5);\n"
    "        for (int ei = 0; ei < 12; ei++) {\n"
    "            if (ei >= extraN) break;\n"
    "            vec4 epk = ext.extra_lights[ei * 4];\n"
    "            vec4 edr = ext.extra_lights[ei * 4 + 1];\n"
    "            vec4 eci = ext.extra_lights[ei * 4 + 2];\n"
    "            vec4 ecp = ext.extra_lights[ei * 4 + 3];\n"
    "            if (ggxOn) {\n"
    "                lit += evalGgxLight(v_wpos, nn, vdir, base_rgb, eff_metal, eff_rough, epk, edr, eci, ecp);\n"
    "            } else {\n"
    "                lit += evalLight(v_wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, epk, edr, eci, ecp);\n"
    "            }\n"
    "        }\n"
    "        if (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) {\n"
    "            bool useEnvTex = env.sky_zenith.w > 1.5;\n"
    "            vec3 hemi = useEnvTex ? sampleEnvEquirect(nn, 1.0, max_rgb) : evalSky(nn, max_rgb);\n"
    "            vec3 refl = nn * (2.0 * dot(nn, vdir)) - vdir;\n"
    "            vec3 env_s = useEnvTex ? sampleEnvEquirect(refl, eff_rough, max_rgb) : evalSky(refl, max_rgb);\n"
    "            if (ggxOn) {\n"
    "                float ndv_i = max(dot(nn, vdir), 0.001);\n"
    "                float f0_di = 0.04 * clamp(ext.extra_meta.y, 0.0, 2.0);\n"
    "                vec3 f0_i = mix(vec3(f0_di), base_rgb, eff_metal);\n"
    "                float om_v = 1.0 - ndv_i; float om_v2 = om_v * om_v; float sch_v = om_v2 * om_v2 * om_v;\n"
    "                vec3 f_ibl = f0_i + (max(vec3(sm), f0_i) - f0_i) * sch_v;\n"
    "                vec3 kd_ibl = (vec3(1.0) - f_ibl) * (1.0 - eff_metal);\n"
    "                float cc_ibl = (ext.pbr_ext.y > 0.0) ? (clamp(ext.pbr_ext.y, 0.0, 1.0) * (1.0 - clamp(ext.pbr_ext.z, 0.04, 1.0)) * (0.04 + 0.96 * sch_v) * 0.5) : 0.0;\n"
    "                vec3 sh_c = max(ext.sheen_color_rough.xyz, vec3(0.0)) * (1.0 - eff_metal);\n"
    "                float sh_sr = clamp(ext.sheen_color_rough.w, 0.05, 1.0);\n"
    "                float sh_ibl_atten = ((sh_c.x + sh_c.y + sh_c.z) > 0.0) ? (1.0 - clamp(max(sh_c.x, max(sh_c.y, sh_c.z)), 0.0, 1.0) * clamp(0.05 + 0.45 * om_v * om_v + 0.20 * sh_sr, 0.0, 0.65)) : 1.0;\n"
    "                vec3 sh_ibl = ((sh_c.x + sh_c.y + sh_c.z) > 0.0) ? (sh_c * ((0.15 + 0.85 * sch_v) * (0.35 + 0.65 * sh_sr) * 0.35)) : vec3(0.0);\n"
    "                lit += ((base_rgb * kd_ibl * (0.5 * sh_ibl_atten) + sh_ibl) * hemi * ao + env_s * (f_ibl * (0.15 + 0.85 * sm * sm) + vec3(cc_ibl)) * ao) * env.sky_horizon.w;\n"
    "            } else {\n"
    "                float cc_boost = (ext.pbr_ext.y > 0.0) ? (clamp(ext.pbr_ext.y, 0.0, 1.0) * (1.0 - clamp(ext.pbr_ext.z, 0.04, 1.0)) * 0.5) : 0.0;\n"
    "                float sw = (0.25 + 0.75 * eff_metal) * sm + cc_boost;\n"
    "                lit += (base_rgb * hemi * 0.5 * ao + env_s * sw) * env.sky_horizon.w;\n"
    "            }\n"
    "        }\n"
    "        vec3 em = (linCol ? srgbToLin3(u.mat_emissive.rgb) : u.mat_emissive.rgb) * max(u.mat_pbr.w, 0.0);\n"
    "        if ((pbr_flags & 4) != 0) {\n"
    "            em *= texture(u_em_tex, v_uv).rgb;\n"
    "        }\n"
    "        lit += em;\n"
    "        lit = applyFog(lit, v_wpos, u.camera_pos.xyz, max_rgb, linCol);\n"
    "        o_col = vec4(clamp(lit, 0.0, max_rgb), clamp(v_alpha * alb.a, 0.0, 1.0));\n"
    "#ifndef FLETCH_OPAQUE_3D\n"
    "        if (o_col.a <= 0.0) discard;\n"
    "#endif\n"
    "        return;\n"
    "    }\n"
    "    vec3 lit = v_other + v_dir0 * sh;\n"
    "    if (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) {\n"
    "        bool useEnvTex = env.sky_zenith.w > 1.5;\n"
    "        float nl = length(v_wnrm);\n"
    "        vec3 wn = (nl > 1e-8) ? (v_wnrm / nl) : vec3(0.0, 1.0, 0.0);\n"
    "        vec3 hemi = useEnvTex ? sampleEnvEquirect(wn, 1.0, max_rgb) : evalSky(wn, max_rgb);\n"
    "        vec3 vd = u.camera_pos.xyz - v_wpos;\n"
    "        float vl = length(vd);\n"
    "        vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0, 0.0, 1.0);\n"
    "        vec3 refl = wn * (2.0 * dot(wn, vdir)) - vdir;\n"
    "        vec3 env_s = useEnvTex ? sampleEnvEquirect(refl, clamp(u.mat_pbr.y, 0.0, 1.0), max_rgb) : evalSky(refl, max_rgb);\n"
    "        float metal = clamp(u.mat_pbr.x, 0.0, 1.0);\n"
    "        float sm = clamp(1.0 - u.mat_pbr.y, 0.0, 1.0);\n"
    "        float spec_w = (0.25 + 0.75 * metal) * sm;\n"
    "        vec3 vBaseIbl = hdrOn ? srgbToLin3(v_base_rgb) : v_base_rgb;\n"
    "        lit += (vBaseIbl * hemi * 0.5 + env_s * spec_w) * env.sky_horizon.w;\n"
    "    }\n"
    "    o_col = texture(u_tex, v_uv) * vec4(clamp(lit, 0.0, max_rgb), v_alpha);\n"
    "#ifndef FLETCH_OPAQUE_3D\n"
    "    if (o_col.a <= 0.0) discard;\n"
    "#endif\n"
    "}\n";

static const char *const kFletchVkVsShadow =
    "#version 450\n"
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec3 a_nrm;\n"
    "layout(location=2) in vec2 a_uv;\n"
    "layout(location=3) in vec4 a_col;\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params; vec4 sky_zenith; vec4 sky_horizon; vec4 sky_ground; vec4 sun_dir_ibl;\n"
    "} env;\n"
    "void main() {\n"
    "    mat4 lvp = mat4(env.lvp_x, env.lvp_y, env.lvp_z, env.lvp_w);\n"
    "    vec4 clip = lvp * vec4(a_pos, 1.0);\n"
    "    clip.y = -clip.y;\n"
    "    gl_Position = clip;\n"
    "}\n";

static const char *const kFletchVkVsShadowInst =
    "#version 450\n"
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec3 a_nrm;\n"
    "layout(location=2) in vec2 a_uv;\n"
    "layout(location=3) in vec4 a_col;\n"
    "struct Inst { vec4 mx; vec4 my; vec4 mz; vec4 mw; vec4 tint; };\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params; vec4 sky_zenith; vec4 sky_horizon; vec4 sky_ground; vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=2, std430) readonly buffer Insts { Inst items[]; } insts;\n"
    "void main() {\n"
    "    Inst ins = insts.items[gl_InstanceIndex];\n"
    "    mat4 mod = mat4(ins.mx, ins.my, ins.mz, ins.mw);\n"
    "    mat4 lvp = mat4(env.lvp_x, env.lvp_y, env.lvp_z, env.lvp_w);\n"
    "    vec4 clip = lvp * (mod * vec4(a_pos, 1.0));\n"
    "    clip.y = -clip.y;\n"
    "    gl_Position = clip;\n"
    "}\n";

static const char *const kFletchVkVsShadowSkinInst =
    "#version 450\n"
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec3 a_nrm;\n"
    "layout(location=2) in vec2 a_uv;\n"
    "layout(location=3) in vec4 a_col;\n"
    "layout(location=10) in uvec4 a_joints;\n"
    "layout(location=11) in vec4 a_weights;\n"
    "struct Inst { vec4 mx; vec4 my; vec4 mz; vec4 mw; vec4 tint; };\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params; vec4 sky_zenith; vec4 sky_horizon; vec4 sky_ground; vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=2, std430) readonly buffer Insts { Inst items[]; } insts;\n"
    "layout(set=1, binding=15, std140) uniform F3dSkinBones { vec4 bone_cols[256]; } f3d_bones;\n"
    "void main() {\n"
    "    vec3 lp = a_pos;\n"
    "    float _wsum = a_weights.x + a_weights.y + a_weights.z + a_weights.w;\n"
    "    if (_wsum > 1e-6) {\n"
    "        uint _j0 = min(a_joints.x, 63u) * 4u; uint _j1 = min(a_joints.y, 63u) * 4u;\n"
    "        uint _j2 = min(a_joints.z, 63u) * 4u; uint _j3 = min(a_joints.w, 63u) * 4u;\n"
    "        vec3 _c0 = f3d_bones.bone_cols[_j0].xyz * a_weights.x + f3d_bones.bone_cols[_j1].xyz * a_weights.y + f3d_bones.bone_cols[_j2].xyz * a_weights.z + f3d_bones.bone_cols[_j3].xyz * a_weights.w;\n"
    "        vec3 _c1 = f3d_bones.bone_cols[_j0+1u].xyz * a_weights.x + f3d_bones.bone_cols[_j1+1u].xyz * a_weights.y + f3d_bones.bone_cols[_j2+1u].xyz * a_weights.z + f3d_bones.bone_cols[_j3+1u].xyz * a_weights.w;\n"
    "        vec3 _c2 = f3d_bones.bone_cols[_j0+2u].xyz * a_weights.x + f3d_bones.bone_cols[_j1+2u].xyz * a_weights.y + f3d_bones.bone_cols[_j2+2u].xyz * a_weights.z + f3d_bones.bone_cols[_j3+2u].xyz * a_weights.w;\n"
    "        vec3 _c3 = f3d_bones.bone_cols[_j0+3u].xyz * a_weights.x + f3d_bones.bone_cols[_j1+3u].xyz * a_weights.y + f3d_bones.bone_cols[_j2+3u].xyz * a_weights.z + f3d_bones.bone_cols[_j3+3u].xyz * a_weights.w;\n"
    "        lp = _c0 * lp.x + _c1 * lp.y + _c2 * lp.z + _c3;\n"
    "    }\n"
    "    Inst ins = insts.items[gl_InstanceIndex];\n"
    "    mat4 mod = mat4(ins.mx, ins.my, ins.mz, ins.mw);\n"
    "    mat4 lvp = mat4(env.lvp_x, env.lvp_y, env.lvp_z, env.lvp_w);\n"
    "    vec4 clip = lvp * (mod * vec4(lp, 1.0));\n"
    "    clip.y = -clip.y;\n"
    "    gl_Position = clip;\n"
    "}\n";

static const char *const kFletchVkVsSkybox =
    "#version 450\n"
    "layout(location=0) out vec2 v_ndc;\n"
    "void main() {\n"
    "    float x = (gl_VertexIndex == 1) ? 3.0 : -1.0;\n"
    "    float y = (gl_VertexIndex == 2) ? 3.0 : -1.0;\n"
    "    gl_Position = vec4(x, y, 1.0, 1.0);\n"
    "    v_ndc = vec2(x, -y);\n"
    "}\n";

static const char *const kFletchVkFsSkybox =
    "#version 450\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params; vec4 sky_zenith; vec4 sky_horizon; vec4 sky_ground; vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=3, std140) uniform SkyU {\n"
    "    vec4 ivp_x; vec4 ivp_y; vec4 ivp_z; vec4 ivp_w; vec4 cam_pos;\n"
    "    vec4 fx_params; vec4 aurora_a; vec4 aurora_b;\n"
    "} su;\n"
    "layout(location=0) in vec2 v_ndc;\n"
    "layout(location=0) out vec4 o_col;\n"
    "void main() {\n"
    "    mat4 ivp = mat4(su.ivp_x, su.ivp_y, su.ivp_z, su.ivp_w);\n"
    "    vec4 far_h = ivp * vec4(v_ndc.x, v_ndc.y, 1.0, 1.0);\n"
    "    vec3 far_p = (abs(far_h.w) > 1e-6) ? (far_h.xyz / far_h.w) : vec3(0.0, 1.0, 0.0);\n"
    "    vec3 dir = far_p - su.cam_pos.xyz;\n"
    "    float dl = length(dir);\n"
    "    vec3 d = (dl > 1e-8) ? (dir / dl) : vec3(0.0);\n"
    "    float eb = (isnan(su.fx_params.w) || isinf(su.fx_params.w)) ? 0.0 : clamp(su.fx_params.w, -0.5, 0.85);\n"
    "    float ey = clamp(d.y + eb, -1.0, 1.0);\n"
    "    float up = clamp(ey, 0.0, 1.0);\n"
    "    float dn = clamp(-ey, 0.0, 1.0);\n"
    "    float mid = 1.0 - up - dn;\n"
    "    // Skybox3D channels evaluate as direct [0, 1] radiance matching eval_sky_rgb and fog.sky_blend == 1.0.\n"
    "    vec3 col = env.sky_horizon.xyz * mid + env.sky_zenith.xyz * up + env.sky_ground.xyz * dn;\n"
    "    float sg = env.sun_dir_ibl.w;\n"
    "    if (sg > 0.0) {\n"
    "        float sl = length(env.sun_dir_ibl.xyz);\n"
    "        vec3 sd_v = (sl > 1e-8) ? (env.sun_dir_ibl.xyz / sl) : vec3(0.0, 1.0, 0.0);\n"
    "        float sd = max(dot(d, sd_v), 0.0);\n"
    "        float g2 = sd * sd; float g8 = g2 * g2 * g2 * g2; float g32 = g8 * g8 * g8 * g8;\n"
    "        col += vec3(1.0, 0.96, 0.85) * (g32 * sg);\n"
    "    }\n"
    "    float sky_max = (su.cam_pos.w > 1.5) ? 65504.0 : 1.0;\n"
    "    col = clamp(col, vec3(0.0), vec3(sky_max));\n"
    "    float star_density = su.fx_params.x;\n"
    "    float aurora_strength = su.fx_params.y;\n"
    "    float t_sky = (isnan(su.fx_params.z) || isinf(su.fx_params.z)) ? 0.0 : su.fx_params.z;\n"
    "    if (star_density > 0.0 && ey > -0.05) {\n"
    "        float sd = clamp(star_density, 0.0, 1.0);\n"
    "        vec3 p = d * 190.0;\n"
    "        vec3 cell = floor(p);\n"
    "        vec3 f = p - cell - vec3(0.5);\n"
    "        float r1 = sin(cell.x * 127.1 + cell.y * 311.7 + cell.z * 74.7) * 43758.5453;\n"
    "        float r2 = sin(cell.x * 269.5 + cell.y * 183.3 + cell.z * 246.1) * 43758.5453;\n"
    "        float r3 = sin(cell.x * 113.5 + cell.y * 271.9 + cell.z * 124.6) * 43758.5453;\n"
    "        float h1 = r1 - floor(r1);\n"
    "        float h2 = r2 - floor(r2);\n"
    "        float h3 = r3 - floor(r3);\n"
    "        float thr = 1.0 - sd * 0.08;\n"
    "        if (h1 > thr) {\n"
    "            float h4 = (h1 * 17.3) - floor(h1 * 17.3);\n"
    "            vec3 ofs = (vec3(h2, h3, h4) - vec3(0.5)) * 0.56;\n"
    "            float dist = length(f - ofs);\n"
    "            float raw = clamp((0.24 - dist) / 0.20, 0.0, 1.0);\n"
    "            float pin = raw * raw * (3.0 - 2.0 * raw);\n"
    "            float core = pin * pin;\n"
    "            float tw = 0.70 + 0.30 * sin(t_sky * 2.5 + h1 * 120.0);\n"
    "            float hf = clamp((ey + 0.05) * 4.0, 0.0, 1.0);\n"
    "            float mag = (h1 - thr) / max(1.0 - thr, 0.0001);\n"
    "            float sb = (0.35 + 1.65 * mag * mag) * core * tw * hf;\n"
    "            vec3 st = mix(vec3(1.0, 0.86, 0.68), vec3(0.76, 0.90, 1.08), h2);\n"
    "            col += st * sb;\n"
    "        }\n"
    "    }\n"
    "    if (aurora_strength > 0.0 && ey > 0.02) {\n"
    "        float ast = max(aurora_strength, 0.0);\n"
    "        float inv_y = 1.0 / max(ey, 0.08);\n"
    "        float px = d.x * inv_y, pz = d.z * inv_y;\n"
    "        float w1 = sin(px * 1.4 + t_sky * 0.35 + sin(pz * 0.9 - t_sky * 0.2) * 1.2);\n"
    "        float w2 = sin(pz * 1.8 - t_sky * 0.28 + cos(px * 1.1 + t_sky * 0.22) * 1.1);\n"
    "        float bw = max(0.0, 0.5 + 0.5 * w1) * max(0.0, 0.5 + 0.5 * w2);\n"
    "        float band = bw * bw * sqrt(bw);\n"
    "        float env_a = clamp((ey - 0.02) * 4.0, 0.0, 1.0) * clamp((1.0 - ey) * 1.8, 0.0, 1.0);\n"
    "        float mk = clamp(0.5 + 0.5 * sin(px * 0.8 + pz * 0.6 + t_sky * 0.18), 0.0, 1.0);\n"
    "        col += mix(su.aurora_a.xyz, su.aurora_b.xyz, mk) * (band * env_a * ast);\n"
    "    }\n"
    "    o_col = vec4(clamp(col, 0.0, sky_max), 1.0);\n"
    "}\n";

static const char *const kFletchVkFs =
    "#version 450\n"
    "layout(set=0, binding=1) uniform sampler2D u_tex;\n"
    "layout(location=0) in vec2 v_uv;\n"
    "layout(location=1) in vec4 v_col;\n"
    "layout(location=0) out vec4 o_col;\n"
    "void main() {\n"
    "    o_col = texture(u_tex, v_uv) * v_col;\n"
    "}\n";

static uint32_t vk_find_mem_type(FLETCH_VK_WIN *win, uint32_t bits, VkMemoryPropertyFlags want) {
    if (!win->vk_mem_props_valid) {
        vkGetPhysicalDeviceMemoryProperties(win->vk_phys, &win->vk_mem_props);
        win->vk_mem_props_valid = 1;
    }
    const VkPhysicalDeviceMemoryProperties *props = &win->vk_mem_props;
    for (uint32_t i = 0u; i < props->memoryTypeCount; i++) {
        if ((bits & (1u << i)) != 0u && (props->memoryTypes[i].propertyFlags & want) == want) {
            return i;
        }
    }
    return UINT32_MAX;
}

static int vk_create_buffer(
    FLETCH_VK_WIN *win,
    VkDeviceSize size,
    VkBufferUsageFlags usage,
    VkMemoryPropertyFlags mem_flags,
    VkBuffer *out_buf,
    VkDeviceMemory *out_mem
) {
    VkBufferCreateInfo bci = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    if (vkCreateBuffer(win->vk_dev, &bci, NULL, out_buf) != VK_SUCCESS) return 0;
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(win->vk_dev, *out_buf, &req);
    uint32_t mt = vk_find_mem_type(win, req.memoryTypeBits, mem_flags);
    if (mt == UINT32_MAX) {
        vkDestroyBuffer(win->vk_dev, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        return 0;
    }
    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = req.size,
        .memoryTypeIndex = mt,
    };
    if (vkAllocateMemory(win->vk_dev, &mai, NULL, out_mem) != VK_SUCCESS) {
        vkDestroyBuffer(win->vk_dev, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        return 0;
    }
    if (vkBindBufferMemory(win->vk_dev, *out_buf, *out_mem, 0u) != VK_SUCCESS) {
        vkFreeMemory(win->vk_dev, *out_mem, NULL);
        vkDestroyBuffer(win->vk_dev, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        *out_mem = VK_NULL_HANDLE;
        return 0;
    }
    return 1;
}

static int vk_create_image_ex(
    FLETCH_VK_WIN *win,
    uint32_t w,
    uint32_t h,
    uint32_t mip_levels,
    VkSampleCountFlagBits samples,
    VkFormat fmt,
    VkImageUsageFlags usage,
    VkImageAspectFlags aspect,
    VkImage *out_img,
    VkDeviceMemory *out_mem,
    VkImageView *out_view
) {
    VkImageCreateInfo ici = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = fmt,
        .extent = { .width = w, .height = h, .depth = 1u },
        .mipLevels = mip_levels,
        .arrayLayers = 1u,
        .samples = samples,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    if (vkCreateImage(win->vk_dev, &ici, NULL, out_img) != VK_SUCCESS) return 0;
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(win->vk_dev, *out_img, &req);
    uint32_t mt = vk_find_mem_type(win, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt == UINT32_MAX) {
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        return 0;
    }
    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = req.size,
        .memoryTypeIndex = mt,
    };
    if (vkAllocateMemory(win->vk_dev, &mai, NULL, out_mem) != VK_SUCCESS) {
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        return 0;
    }
    if (vkBindImageMemory(win->vk_dev, *out_img, *out_mem, 0u) != VK_SUCCESS) {
        vkFreeMemory(win->vk_dev, *out_mem, NULL);
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        *out_mem = VK_NULL_HANDLE;
        return 0;
    }
    VkImageViewCreateInfo vci = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = *out_img,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = fmt,
        .subresourceRange = {
            .aspectMask = aspect,
            .baseMipLevel = 0u,
            .levelCount = mip_levels,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        },
    };
    if (vkCreateImageView(win->vk_dev, &vci, NULL, out_view) != VK_SUCCESS) {
        vkFreeMemory(win->vk_dev, *out_mem, NULL);
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        *out_mem = VK_NULL_HANDLE;
        return 0;
    }
    return 1;
}

static int vk_create_image(
    FLETCH_VK_WIN *win,
    uint32_t w,
    uint32_t h,
    VkFormat fmt,
    VkImageUsageFlags usage,
    VkImageAspectFlags aspect,
    VkImage *out_img,
    VkDeviceMemory *out_mem,
    VkImageView *out_view
) {
    return vk_create_image_ex(win, w, h, 1u, VK_SAMPLE_COUNT_1_BIT, fmt, usage, aspect, out_img, out_mem, out_view);
}



static VkDeviceSize vk_align_up(VkDeviceSize v, VkDeviceSize align) {
    if (align <= 1u) return v;
    VkDeviceSize rem = v % align;
    if (rem == 0u) return v;
    VkDeviceSize pad = align - rem;
    return (v > UINT64_MAX - pad) ? UINT64_MAX : (v + pad);
}

static VkDeviceSize vk_max_align(VkDeviceSize a, VkDeviceSize b) {
    return a >= b ? a : b;
}

static FletchVkAlloc vk_alloc_dedicated(VkDeviceMemory mem) {
    FletchVkAlloc a;
    memset(&a, 0, sizeof(a));
    a.mem = mem;
    return a;
}

static int vk_slab_alloc(
    FLETCH_VK_WIN *win,
    VkMemoryRequirements req,
    VkMemoryPropertyFlags mem_flags,
    uint8_t is_image,
    FletchVkAlloc *out_alloc
) {
    memset(out_alloc, 0, sizeof(*out_alloc));
    uint32_t mt = vk_find_mem_type(win, req.memoryTypeBits, mem_flags);
    if (mt == UINT32_MAX) return 0;
    const VkDeviceSize slab_sz = FLETCH_VK_IS_ANDROID ? (16u * 1024u * 1024u) : (32u * 1024u * 1024u);
    uint8_t host_vis = ((mem_flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0u) ? 1u : 0u;
    // Oversized allocations bypass slabs and use dedicated VkDeviceMemory.
    if (req.size > slab_sz / 2u) {
        VkMemoryAllocateInfo mai = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
            .allocationSize = req.size,
            .memoryTypeIndex = mt,
        };
        VkDeviceMemory mem = VK_NULL_HANDLE;
        if (vkAllocateMemory(win->vk_dev, &mai, NULL, &mem) != VK_SUCCESS) return 0;
        *out_alloc = vk_alloc_dedicated(mem);
        out_alloc->size = req.size;
        return 1;
    }
    // First-fit aligned search across matching existing slabs (type, image/buffer class, host visibility).
    VkDeviceSize align = req.alignment > 0u ? req.alignment : 1u;
    for (size_t si = 0u; si < win->vk_slab_len; si++) {
        FletchVkSlab *sl = &win->vk_slabs[si];
        if (sl->mem == VK_NULL_HANDLE || sl->mem_type != mt || sl->is_image != is_image || sl->host_visible != host_vis) continue;
        for (size_t fi = 0u; fi < sl->free_len; fi++) {
            FletchVkSlabRange r = sl->free_list[fi];
            VkDeviceSize off = vk_align_up(r.off, align);
            if (off < r.off || off > r.off + r.size) continue;
            VkDeviceSize end_req = off + req.size;
            VkDeviceSize r_end = r.off + r.size;
            if (end_req < off || end_req > r_end) continue;
            // Reserve free_list capacity ahead of time so vk_free_alloc cannot OOM and leak a range.
            size_t need_cap = sl->free_len + sl->live_allocs + 2u;
            if (sl->free_cap < need_cap) {
                size_t nc = sl->free_cap == 0u ? 16u : sl->free_cap;
                while (nc < need_cap) {
                    if (nc > SIZE_MAX / 2u) { nc = need_cap; break; }
                    nc *= 2u;
                }
                FletchVkSlabRange *nf = realloc(sl->free_list, nc * sizeof(FletchVkSlabRange));
                if (nf == NULL) continue;
                sl->free_list = nf;
                sl->free_cap = nc;
            }
            VkDeviceSize head = off - r.off;
            VkDeviceSize tail = r_end - end_req;
            // Carve out [off, end_req) and keep any aligned head/tail remainder in the free list.
            if (head > 0u && tail > 0u) {
                sl->free_list[fi].size = head;
                memmove(&sl->free_list[fi + 2u], &sl->free_list[fi + 1u], (sl->free_len - fi - 1u) * sizeof(FletchVkSlabRange));
                sl->free_list[fi + 1u].off = end_req;
                sl->free_list[fi + 1u].size = tail;
                sl->free_len += 1u;
            } else if (head > 0u) {
                sl->free_list[fi].size = head;
            } else if (tail > 0u) {
                sl->free_list[fi].off = end_req;
                sl->free_list[fi].size = tail;
            } else {
                memmove(&sl->free_list[fi], &sl->free_list[fi + 1u], (sl->free_len - fi - 1u) * sizeof(FletchVkSlabRange));
                sl->free_len -= 1u;
            }
            sl->live_allocs += 1u;
            out_alloc->mem = sl->mem;
            out_alloc->off = off;
            out_alloc->size = req.size;
            out_alloc->mapped = sl->mapped;
            out_alloc->slab_plus_one = (uint32_t)(si + 1u);
            return 1;
        }
    }
    // No existing slab fit: grow the slab table and allocate a new 16/32 MiB slab.
    if (win->vk_slab_len == win->vk_slab_cap) {
        size_t nc = win->vk_slab_cap == 0u ? 8u : win->vk_slab_cap * 2u;
        FletchVkSlab *ns = realloc(win->vk_slabs, nc * sizeof(FletchVkSlab));
        if (ns == NULL) return 0;
        memset(ns + win->vk_slab_cap, 0, (nc - win->vk_slab_cap) * sizeof(FletchVkSlab));
        win->vk_slabs = ns;
        win->vk_slab_cap = nc;
    }
    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = slab_sz,
        .memoryTypeIndex = mt,
    };
    VkDeviceMemory mem = VK_NULL_HANDLE;
    if (vkAllocateMemory(win->vk_dev, &mai, NULL, &mem) != VK_SUCCESS) return 0;
    // Persistently map host-visible slabs once so sub-allocations avoid per-upload map/unmap overhead.
    void *mapped = NULL;
    if (host_vis) {
        if (vkMapMemory(win->vk_dev, mem, 0u, slab_sz, 0u, &mapped) != VK_SUCCESS || mapped == NULL) {
            vkFreeMemory(win->vk_dev, mem, NULL);
            return 0;
        }
    }
    FletchVkSlabRange *fl = malloc(16u * sizeof(FletchVkSlabRange));
    if (fl == NULL) {
        if (mapped != NULL) vkUnmapMemory(win->vk_dev, mem);
        vkFreeMemory(win->vk_dev, mem, NULL);
        return 0;
    }
    // Place the new allocation at offset 0 and record the trailing bytes as the initial free range.
    size_t idx = win->vk_slab_len++;
    FletchVkSlab *sl = &win->vk_slabs[idx];
    sl->mem = mem;
    sl->cap = slab_sz;
    sl->mem_type = mt;
    sl->is_image = is_image;
    sl->host_visible = host_vis;
    sl->mapped = mapped;
    sl->free_list = fl;
    sl->free_cap = 16u;
    sl->live_allocs = 1u;
    if (req.size < slab_sz) {
        sl->free_list[0].off = req.size;
        sl->free_list[0].size = slab_sz - req.size;
        sl->free_len = 1u;
    } else {
        sl->free_len = 0u;
    }
    out_alloc->mem = mem;
    out_alloc->off = 0u;
    out_alloc->size = req.size;
    out_alloc->mapped = mapped;
    out_alloc->slab_plus_one = (uint32_t)(idx + 1u);
    return 1;
}

static void vk_free_alloc(FLETCH_VK_WIN *win, FletchVkAlloc alloc) {
    if (alloc.mem == VK_NULL_HANDLE) return;
    if (alloc.slab_plus_one == 0u) {
        vkFreeMemory(win->vk_dev, alloc.mem, NULL);
        return;
    }
    size_t si = (size_t)(alloc.slab_plus_one - 1u);
    if (si >= win->vk_slab_len || win->vk_slabs[si].mem != alloc.mem || alloc.size == 0u) return;
    FletchVkSlab *sl = &win->vk_slabs[si];
    if (sl->live_allocs > 0u) sl->live_allocs -= 1u;
    size_t pos = 0u;
    while (pos < sl->free_len && sl->free_list[pos].off < alloc.off) pos += 1u;
    int merge_prev = (pos > 0u && sl->free_list[pos - 1u].off + sl->free_list[pos - 1u].size == alloc.off);
    int merge_next = (pos < sl->free_len && alloc.off + alloc.size == sl->free_list[pos].off);
    if (merge_prev && merge_next) {
        sl->free_list[pos - 1u].size += alloc.size + sl->free_list[pos].size;
        memmove(&sl->free_list[pos], &sl->free_list[pos + 1u], (sl->free_len - pos - 1u) * sizeof(FletchVkSlabRange));
        sl->free_len -= 1u;
    } else if (merge_prev) {
        sl->free_list[pos - 1u].size += alloc.size;
    } else if (merge_next) {
        sl->free_list[pos].off = alloc.off;
        sl->free_list[pos].size += alloc.size;
    } else {
        if (sl->free_len == sl->free_cap) {
            size_t nc = sl->free_cap == 0u ? 16u : sl->free_cap * 2u;
            FletchVkSlabRange *nf = realloc(sl->free_list, nc * sizeof(FletchVkSlabRange));
            if (nf == NULL) return;
            sl->free_list = nf;
            sl->free_cap = nc;
        }
        memmove(&sl->free_list[pos + 1u], &sl->free_list[pos], (sl->free_len - pos) * sizeof(FletchVkSlabRange));
        sl->free_list[pos].off = alloc.off;
        sl->free_list[pos].size = alloc.size;
        sl->free_len += 1u;
    }
}

static int vk_create_buffer_suballoc(
    FLETCH_VK_WIN *win,
    VkDeviceSize size,
    VkBufferUsageFlags usage,
    VkMemoryPropertyFlags mem_flags,
    VkBuffer *out_buf,
    FletchVkAlloc *out_alloc
) {
    memset(out_alloc, 0, sizeof(*out_alloc));
    VkBufferCreateInfo bci = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    if (vkCreateBuffer(win->vk_dev, &bci, NULL, out_buf) != VK_SUCCESS) return 0;
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(win->vk_dev, *out_buf, &req);
    if (!vk_slab_alloc(win, req, mem_flags, 0u, out_alloc)) {
        vkDestroyBuffer(win->vk_dev, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        return 0;
    }
    if (vkBindBufferMemory(win->vk_dev, *out_buf, out_alloc->mem, out_alloc->off) != VK_SUCCESS) {
        vk_free_alloc(win, *out_alloc);
        memset(out_alloc, 0, sizeof(*out_alloc));
        vkDestroyBuffer(win->vk_dev, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        return 0;
    }
    return 1;
}

static int vk_write_alloc(FLETCH_VK_WIN *win, FletchVkAlloc alloc, const void *src, size_t nbytes) {
    if (alloc.mapped != NULL) {
        memcpy((uint8_t *)alloc.mapped + alloc.off, src, nbytes);
        return 1;
    }
    void *ptr = NULL;
    if (vkMapMemory(win->vk_dev, alloc.mem, alloc.off, (VkDeviceSize)nbytes, 0u, &ptr) != VK_SUCCESS || ptr == NULL) {
        return 0;
    }
    memcpy(ptr, src, nbytes);
    vkUnmapMemory(win->vk_dev, alloc.mem);
    return 1;
}

static int vk_create_image_suballoc(
    FLETCH_VK_WIN *win,
    uint32_t w,
    uint32_t h,
    uint32_t mip_levels,
    VkSampleCountFlagBits samples,
    VkFormat fmt,
    VkImageUsageFlags usage,
    VkImageAspectFlags aspect,
    VkImage *out_img,
    FletchVkAlloc *out_alloc,
    VkImageView *out_view
) {
    memset(out_alloc, 0, sizeof(*out_alloc));
    VkImageCreateInfo ici = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = fmt,
        .extent = { .width = w, .height = h, .depth = 1u },
        .mipLevels = mip_levels,
        .arrayLayers = 1u,
        .samples = samples,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    if (vkCreateImage(win->vk_dev, &ici, NULL, out_img) != VK_SUCCESS) return 0;
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(win->vk_dev, *out_img, &req);
    if (!vk_slab_alloc(win, req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 1u, out_alloc)) {
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        return 0;
    }
    if (vkBindImageMemory(win->vk_dev, *out_img, out_alloc->mem, out_alloc->off) != VK_SUCCESS) {
        vk_free_alloc(win, *out_alloc);
        memset(out_alloc, 0, sizeof(*out_alloc));
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        return 0;
    }
    VkImageViewCreateInfo vci = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = *out_img,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = fmt,
        .subresourceRange = {
            .aspectMask = aspect,
            .baseMipLevel = 0u,
            .levelCount = mip_levels,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        },
    };
    if (vkCreateImageView(win->vk_dev, &vci, NULL, out_view) != VK_SUCCESS) {
        vk_free_alloc(win, *out_alloc);
        memset(out_alloc, 0, sizeof(*out_alloc));
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        *out_view = VK_NULL_HANDLE;
        return 0;
    }
    return 1;
}

static FletchVkFrame *vk_retire_target_frame(FLETCH_VK_WIN *win) {
    if (win->vk_frame_recording) {
        return &win->vk_frames[win->vk_frame_idx];
    }
    FletchVkFrame *best_f = NULL;
    uint64_t best_seq = 0u;
    for (uint32_t i = 0u; i < FLETCH_VK_FRAMES_IN_FLIGHT; i++) {
        if (win->vk_frames[i].submitted_seq > best_seq) {
            best_seq = win->vk_frames[i].submitted_seq;
            best_f = &win->vk_frames[i];
        }
    }
    return best_f;
}

static void vk_retire_buf_alloc(FLETCH_VK_WIN *win, FletchVkFrame *f, VkBuffer buf, FletchVkAlloc alloc) {
    if (buf == VK_NULL_HANDLE && alloc.mem == VK_NULL_HANDLE) return;
    if (f->retired_buf_len == f->retired_buf_cap) {
        size_t nc = f->retired_buf_cap == 0u ? 8u : f->retired_buf_cap * 2u;
        FletchVkRetiredBuf *nr = realloc(f->retired_bufs, nc * sizeof(FletchVkRetiredBuf));
        if (nr == NULL) {
            if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
                win->vk_ready = 0;
                win->vk_lost = 1;
            }
            if (buf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, buf, NULL);
            vk_free_alloc(win, alloc);
            return;
        }
        f->retired_bufs = nr;
        f->retired_buf_cap = nc;
    }
    f->retired_bufs[f->retired_buf_len].buf = buf;
    f->retired_bufs[f->retired_buf_len].alloc = alloc;
    f->retired_buf_len += 1u;
}

static void vk_retire_buf(FLETCH_VK_WIN *win, FletchVkFrame *f, VkBuffer buf, VkDeviceMemory mem) {
    vk_retire_buf_alloc(win, f, buf, vk_alloc_dedicated(mem));
}

static void vk_retire_buf_alloc_safe(FLETCH_VK_WIN *win, VkBuffer buf, FletchVkAlloc alloc) {
    if (buf == VK_NULL_HANDLE && alloc.mem == VK_NULL_HANDLE) return;
    FletchVkFrame *f = vk_retire_target_frame(win);
    if (f != NULL) {
        vk_retire_buf_alloc(win, f, buf, alloc);
        return;
    }
    if (buf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, buf, NULL);
    vk_free_alloc(win, alloc);
}

static void vk_retire_img_safe(FLETCH_VK_WIN *win, VkImage img, VkImageView view, FletchVkAlloc alloc) {
    if (img == VK_NULL_HANDLE && view == VK_NULL_HANDLE && alloc.mem == VK_NULL_HANDLE) return;
    FletchVkFrame *f = vk_retire_target_frame(win);
    if (f == NULL) {
        if (view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, view, NULL);
        if (img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, img, NULL);
        vk_free_alloc(win, alloc);
        return;
    }
    if (f->retired_img_len == f->retired_img_cap) {
        size_t nc = f->retired_img_cap == 0u ? 8u : f->retired_img_cap * 2u;
        FletchVkRetiredImg *nr = realloc(f->retired_imgs, nc * sizeof(FletchVkRetiredImg));
        if (nr == NULL) {
            if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
            if (view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, view, NULL);
            if (img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, img, NULL);
            vk_free_alloc(win, alloc);
            return;
        }
        f->retired_imgs = nr;
        f->retired_img_cap = nc;
    }
    f->retired_imgs[f->retired_img_len].img = img;
    f->retired_imgs[f->retired_img_len].view = view;
    f->retired_imgs[f->retired_img_len].alloc = alloc;
    f->retired_img_len += 1u;
}

static void vk_retire_fb_safe(FLETCH_VK_WIN *win, VkFramebuffer fb) {
    if (fb == VK_NULL_HANDLE) return;
    FletchVkFrame *f = vk_retire_target_frame(win);
    if (f == NULL) { vkDestroyFramebuffer(win->vk_dev, fb, NULL); return; }
    if (f->retired_fb_len == f->retired_fb_cap) {
        size_t nc = f->retired_fb_cap == 0u ? 8u : f->retired_fb_cap * 2u;
        VkFramebuffer *nr = realloc(f->retired_fbs, nc * sizeof(VkFramebuffer));
        if (nr == NULL) {
            if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
            vkDestroyFramebuffer(win->vk_dev, fb, NULL);
            return;
        }
        f->retired_fbs = nr;
        f->retired_fb_cap = nc;
    }
    f->retired_fbs[f->retired_fb_len++] = fb;
}

static void vk_retire_pipe_safe(FLETCH_VK_WIN *win, VkPipeline pipe) {
    if (pipe == VK_NULL_HANDLE) return;
    FletchVkFrame *f = vk_retire_target_frame(win);
    if (f == NULL) { vkDestroyPipeline(win->vk_dev, pipe, NULL); return; }
    if (f->retired_pipe_len == f->retired_pipe_cap) {
        size_t nc = f->retired_pipe_cap == 0u ? 16u : f->retired_pipe_cap * 2u;
        VkPipeline *nr = realloc(f->retired_pipes, nc * sizeof(VkPipeline));
        if (nr == NULL) {
            if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
            vkDestroyPipeline(win->vk_dev, pipe, NULL);
            return;
        }
        f->retired_pipes = nr;
        f->retired_pipe_cap = nc;
    }
    f->retired_pipes[f->retired_pipe_len++] = pipe;
}

static void vk_retire_sh_mod_safe(FLETCH_VK_WIN *win, VkShaderModule mod) {
    if (mod == VK_NULL_HANDLE) return;
    FletchVkFrame *f = vk_retire_target_frame(win);
    if (f == NULL) { vkDestroyShaderModule(win->vk_dev, mod, NULL); return; }
    if (f->retired_sh_mod_len == f->retired_sh_mod_cap) {
        size_t nc = f->retired_sh_mod_cap == 0u ? 8u : f->retired_sh_mod_cap * 2u;
        VkShaderModule *nr = realloc(f->retired_sh_mods, nc * sizeof(VkShaderModule));
        if (nr == NULL) {
            if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
            vkDestroyShaderModule(win->vk_dev, mod, NULL);
            return;
        }
        f->retired_sh_mods = nr;
        f->retired_sh_mod_cap = nc;
    }
    f->retired_sh_mods[f->retired_sh_mod_len++] = mod;
}

static void vk_retire_desc(FLETCH_VK_WIN *win, FletchVkFrame *f, VkDescriptorSet ds) {
    if (ds == VK_NULL_HANDLE) return;
    if (f->retired_desc_len == f->retired_desc_cap) {
        size_t nc = f->retired_desc_cap == 0u ? 16u : f->retired_desc_cap * 2u;
        VkDescriptorSet *nr = realloc(f->retired_descs, nc * sizeof(VkDescriptorSet));
        if (nr == NULL) {
            if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
                win->vk_ready = 0;
                win->vk_lost = 1;
            }
            vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, 1u, &ds);
            return;
        }
        f->retired_descs = nr;
        f->retired_desc_cap = nc;
    }
    f->retired_descs[f->retired_desc_len++] = ds;
}

static void vk_retire_desc_safe(FLETCH_VK_WIN *win, VkDescriptorSet ds) {
    if (ds == VK_NULL_HANDLE) return;
    FletchVkFrame *f = vk_retire_target_frame(win);
    if (f != NULL) {
        vk_retire_desc(win, f, ds);
        return;
    }
    if (win->vk_desc_pool != VK_NULL_HANDLE) {
        vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, 1u, &ds);
    }
}

static void vk_reclaim_frame(FLETCH_VK_WIN *win, FletchVkFrame *f) {
    for (size_t i = 0u; i < f->retired_fb_len; i++) {
        if (f->retired_fbs[i] != VK_NULL_HANDLE) vkDestroyFramebuffer(win->vk_dev, f->retired_fbs[i], NULL);
    }
    f->retired_fb_len = 0u;
    for (size_t i = 0u; i < f->retired_pipe_len; i++) {
        if (f->retired_pipes[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, f->retired_pipes[i], NULL);
    }
    f->retired_pipe_len = 0u;
    for (size_t i = 0u; i < f->retired_sh_mod_len; i++) {
        if (f->retired_sh_mods[i] != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, f->retired_sh_mods[i], NULL);
    }
    f->retired_sh_mod_len = 0u;
    if (f->retired_desc_len > 0u && win->vk_desc_pool != VK_NULL_HANDLE) {
        vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, (uint32_t)f->retired_desc_len, f->retired_descs);
    }
    f->retired_desc_len = 0u;
    for (size_t i = 0u; i < f->retired_img_len; i++) {
        if (f->retired_imgs[i].view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, f->retired_imgs[i].view, NULL);
        if (f->retired_imgs[i].img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, f->retired_imgs[i].img, NULL);
        vk_free_alloc(win, f->retired_imgs[i].alloc);
    }
    f->retired_img_len = 0u;
    for (size_t i = 0u; i < f->retired_buf_len; i++) {
        if (f->retired_bufs[i].buf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, f->retired_bufs[i].buf, NULL);
        vk_free_alloc(win, f->retired_bufs[i].alloc);
    }
    f->retired_buf_len = 0u;
    for (size_t i = 0u; i < f->desc_pool_len; i++) {
        if (f->desc_pools[i] != VK_NULL_HANDLE) {
            (void)vkResetDescriptorPool(win->vk_dev, f->desc_pools[i], 0u);
        }
    }
    f->desc_pool_cur = 0u;
    f->arena_off = 0u;
    f->arena_zero_ready = 0u;
    f->inst_off = (f->inst_buf != VK_NULL_HANDLE) ? vk_align_up(sizeof(FLETCH_VK_TYPE(Instance3D)), win->vk_ssbo_align) : 0u;
    f->env_cache_valid = 0u;
    f->ext_cache_valid = 0u;
    f->c3d_params_valid = 0u;
    if (f->s0_cache != NULL && f->s0_cache_cap > 0u) {
        memset(f->s0_cache, 0, f->s0_cache_cap * sizeof(FletchVkS0CacheEntry));
    }
    f->s0_cache_len = 0u;
    if (f->s1_cache != NULL && f->s1_cache_cap > 0u) {
        memset(f->s1_cache, 0, f->s1_cache_cap * sizeof(FletchVkS1CacheEntry));
    }
    f->s1_cache_len = 0u;
    f->vb2d_off = 0u;
    f->ib2d_off = 0u;
    f->submitted_seq = 0u;
}

static int vk_add_frame_desc_pool(FLETCH_VK_WIN *win, FletchVkFrame *f) {
    VkDescriptorPoolSize ps[5] = {
        { .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1024u },
        { .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = 2048u },
        { .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 4096u },
        { .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, .descriptorCount = 1024u },
        { .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 256u },
    };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = 0u,
        .maxSets = 1024u,
        .poolSizeCount = 5u,
        .pPoolSizes = ps,
    };
    VkDescriptorPool pool = VK_NULL_HANDLE;
    if (vkCreateDescriptorPool(win->vk_dev, &dpci, NULL, &pool) != VK_SUCCESS || pool == VK_NULL_HANDLE) {
        return 0;
    }
    if (f->desc_pool_len == f->desc_pool_cap) {
        size_t nc = f->desc_pool_cap == 0u ? 4u : f->desc_pool_cap * 2u;
        VkDescriptorPool *np = realloc(f->desc_pools, nc * sizeof(VkDescriptorPool));
        if (np == NULL) {
            vkDestroyDescriptorPool(win->vk_dev, pool, NULL);
            return 0;
        }
        f->desc_pools = np;
        f->desc_pool_cap = nc;
    }
    f->desc_pools[f->desc_pool_len++] = pool;
    return 1;
}

static int vk_alloc_frame_desc(FLETCH_VK_WIN *win, VkDescriptorSetLayout dsl, VkDescriptorSet *out_ds) {
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    for (int attempt = 0; attempt < 4; attempt++) {
        if (f->desc_pool_cur >= f->desc_pool_len) {
            if (!vk_add_frame_desc_pool(win, f)) return 0;
        }
        VkDescriptorSetAllocateInfo dsai = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool = f->desc_pools[f->desc_pool_cur],
            .descriptorSetCount = 1u,
            .pSetLayouts = &dsl,
        };
        VkResult r = vkAllocateDescriptorSets(win->vk_dev, &dsai, out_ds);
        if (r == VK_SUCCESS) return 1;
        if (r == VK_ERROR_OUT_OF_POOL_MEMORY || r == VK_ERROR_FRAGMENTED_POOL) {
            f->desc_pool_cur += 1u;
            continue;
        }
        return 0;
    }
    return 0;
}

static int vk_wait_frame_fence(FLETCH_VK_WIN *win, uint32_t fi) {
    FletchVkFrame *f = &win->vk_frames[fi];
    if (f->fence == VK_NULL_HANDLE) return 1;
    VkResult wr = vkWaitForFences(win->vk_dev, 1u, &f->fence, VK_TRUE, UINT64_MAX);
    if (wr != VK_SUCCESS) {
        if (wr == VK_ERROR_DEVICE_LOST) {
            win->vk_ready = 0;
            win->vk_lost = 1;
        }
        return 0;
    }
    vk_reclaim_frame(win, f);
    return 1;
}

static VkCommandBuffer vk_ensure_frame_cb(FLETCH_VK_WIN *win) {
    if (!win->vk_ready || win->vk_lost) return VK_NULL_HANDLE;
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    if (win->vk_frame_recording) return f->cb;
    if (!vk_wait_frame_fence(win, win->vk_frame_idx)) return VK_NULL_HANDLE;
    if (vkResetCommandPool(win->vk_dev, f->cmd_pool, 0u) != VK_SUCCESS) return VK_NULL_HANDLE;
    VkCommandBufferBeginInfo bi = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    if (vkBeginCommandBuffer(f->cb, &bi) != VK_SUCCESS) return VK_NULL_HANDLE;
    win->vk_frame_recording = 1;
    win->vk_frame_has_cmds = 0;
    win->staged_2d_vstart = 0u;
    win->staged_2d_istart = 0u;
    win->staged_2d_vcount = 0u;
    win->staged_2d_icount = 0u;
    win->staged_2d_cmd_len = 0u;
    return f->cb;
}

static inline void vk_reset_rp_shadow(FLETCH_VK_WIN *win) {
    win->vk_rp_bound_pipe = VK_NULL_HANDLE;
    win->vk_rp_bound_layout = VK_NULL_HANDLE;
    win->vk_rp_bound_vb[0] = VK_NULL_HANDLE;
    win->vk_rp_bound_vb[1] = VK_NULL_HANDLE;
    win->vk_rp_bound_vb[2] = VK_NULL_HANDLE;
    win->vk_rp_bound_vb_off[0] = 0u;
    win->vk_rp_bound_vb_off[1] = 0u;
    win->vk_rp_bound_vb_off[2] = 0u;
    win->vk_rp_bound_ib = VK_NULL_HANDLE;
    win->vk_rp_bound_ib_off = 0u;
    win->vk_rp_bound_ds[0] = VK_NULL_HANDLE;
    win->vk_rp_bound_ds[1] = VK_NULL_HANDLE;
    win->vk_rp_ds_valid[0] = 0u;
    win->vk_rp_ds_valid[1] = 0u;
    win->vk_rp_vp_valid = 0u;
    win->vk_rp_sc_valid = 0u;
    win->vk_rp_stref_valid = 0u;
    win->vk_rp_pc_valid = 0u;
}

static inline void vk_end_active_rp(FLETCH_VK_WIN *win) {
    if (win->vk_rp_active_fb != VK_NULL_HANDLE && win->vk_frame_recording) {
        vkCmdEndRenderPass(win->vk_frames[win->vk_frame_idx].cb);
    }
    win->vk_rp_active_fb = VK_NULL_HANDLE;
    win->vk_rp_active_rp = VK_NULL_HANDLE;
    win->vk_rp_active_shadow = 0;
    win->vk_rp_active_w = 0u;
    win->vk_rp_active_h = 0u;
    vk_reset_rp_shadow(win);
}

static inline void vk_cmd_bind_pipe(FLETCH_VK_WIN *win, VkCommandBuffer cb, VkPipeline pipe, VkPipelineLayout layout) {
    if (win->vk_rp_bound_layout != layout) {
        win->vk_rp_bound_layout = layout;
        win->vk_rp_ds_valid[0] = 0u;
        win->vk_rp_ds_valid[1] = 0u;
        win->vk_rp_pc_valid = 0u;
    }
    if (win->vk_rp_bound_pipe != pipe) {
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        win->vk_rp_bound_pipe = pipe;
        win->vk_rp_stref_valid = 0u;
    }
}

static inline void vk_cmd_set_vp(FLETCH_VK_WIN *win, VkCommandBuffer cb, VkViewport vp) {
    if (!win->vk_rp_vp_valid || win->vk_rp_vp.x != vp.x || win->vk_rp_vp.y != vp.y ||
        win->vk_rp_vp.width != vp.width || win->vk_rp_vp.height != vp.height ||
        win->vk_rp_vp.minDepth != vp.minDepth || win->vk_rp_vp.maxDepth != vp.maxDepth) {
        vkCmdSetViewport(cb, 0u, 1u, &vp);
        win->vk_rp_vp = vp;
        win->vk_rp_vp_valid = 1u;
    }
}

static inline void vk_cmd_set_sc(FLETCH_VK_WIN *win, VkCommandBuffer cb, VkRect2D sc) {
    if (!win->vk_rp_sc_valid || win->vk_rp_sc.offset.x != sc.offset.x || win->vk_rp_sc.offset.y != sc.offset.y ||
        win->vk_rp_sc.extent.width != sc.extent.width || win->vk_rp_sc.extent.height != sc.extent.height) {
        vkCmdSetScissor(cb, 0u, 1u, &sc);
        win->vk_rp_sc = sc;
        win->vk_rp_sc_valid = 1u;
    }
}

static inline void vk_cmd_set_stref(FLETCH_VK_WIN *win, VkCommandBuffer cb, uint32_t stref) {
    if (!win->vk_rp_stref_valid || win->vk_rp_stref != stref) {
        vkCmdSetStencilReference(cb, VK_STENCIL_FACE_FRONT_AND_BACK, stref);
        win->vk_rp_stref = stref;
        win->vk_rp_stref_valid = 1u;
    }
}

static inline void vk_cmd_push_pc(FLETCH_VK_WIN *win, VkCommandBuffer cb, VkPipelineLayout layout, const float pc[2]) {
    if (!win->vk_rp_pc_valid || win->vk_rp_bound_layout != layout || win->vk_rp_pc[0] != pc[0] || win->vk_rp_pc[1] != pc[1]) {
        vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_VERTEX_BIT, 0u, 8u, pc);
        win->vk_rp_pc[0] = pc[0];
        win->vk_rp_pc[1] = pc[1];
        win->vk_rp_pc_valid = 1u;
    }
}

static inline void vk_cmd_bind_vb(FLETCH_VK_WIN *win, VkCommandBuffer cb, uint32_t binding, VkBuffer buf, VkDeviceSize off) {
    if (binding < 3u && (win->vk_rp_bound_vb[binding] != buf || win->vk_rp_bound_vb_off[binding] != off)) {
        vkCmdBindVertexBuffers(cb, binding, 1u, &buf, &off);
        win->vk_rp_bound_vb[binding] = buf;
        win->vk_rp_bound_vb_off[binding] = off;
    }
}

static inline void vk_cmd_bind_ib(FLETCH_VK_WIN *win, VkCommandBuffer cb, VkBuffer buf, VkDeviceSize off) {
    if (win->vk_rp_bound_ib != buf || win->vk_rp_bound_ib_off != off) {
        vkCmdBindIndexBuffer(cb, buf, off, VK_INDEX_TYPE_UINT32);
        win->vk_rp_bound_ib = buf;
        win->vk_rp_bound_ib_off = off;
    }
}

static inline void vk_cmd_bind_ds0(FLETCH_VK_WIN *win, VkCommandBuffer cb, VkPipelineLayout layout, VkDescriptorSet ds, uint32_t dyn_count, const uint32_t *dyn_offs) {
    uint32_t d0 = dyn_count > 0u ? dyn_offs[0] : 0u;
    if (!win->vk_rp_ds_valid[0] || win->vk_rp_bound_layout != layout || win->vk_rp_bound_ds[0] != ds || win->vk_rp_bound_ds0_dyn != d0) {
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0u, 1u, &ds, dyn_count, dyn_offs);
        win->vk_rp_bound_ds[0] = ds;
        win->vk_rp_bound_ds0_dyn = d0;
        win->vk_rp_ds_valid[0] = 1u;
    }
}

static inline void vk_cmd_bind_ds1(FLETCH_VK_WIN *win, VkCommandBuffer cb, VkPipelineLayout layout, VkDescriptorSet ds, const uint32_t dyn_offs[5]) {
    if (!win->vk_rp_ds_valid[1] || win->vk_rp_bound_layout != layout || win->vk_rp_bound_ds[1] != ds ||
        memcmp(win->vk_rp_bound_ds1_dyn, dyn_offs, 5u * sizeof(uint32_t)) != 0) {
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1u, 1u, &ds, 5u, dyn_offs);
        win->vk_rp_bound_ds[1] = ds;
        memcpy(win->vk_rp_bound_ds1_dyn, dyn_offs, 5u * sizeof(uint32_t));
        win->vk_rp_ds_valid[1] = 1u;
    }
}

static int vk_submit_frame_cb(
    FLETCH_VK_WIN *win,
    VkSemaphore wait_sem,
    VkPipelineStageFlags wait_stage,
    VkSemaphore sig_sem,
    int wait_now
) {
    if (!win->vk_frame_recording) return 1;
    vk_end_active_rp(win);
    uint32_t fi = win->vk_frame_idx;
    FletchVkFrame *f = &win->vk_frames[fi];
    if (vkEndCommandBuffer(f->cb) != VK_SUCCESS) {
        win->vk_frame_recording = 0;
        win->vk_frame_has_cmds = 0;
        win->staged_2d_vstart = 0u;
        win->staged_2d_istart = 0u;
        win->staged_2d_vcount = 0u;
        win->staged_2d_icount = 0u;
        win->staged_2d_cmd_len = 0u;
        f->vb2d_off = 0u;
        f->ib2d_off = 0u;
        win->vk_ready = 0;
        win->vk_lost = 1;
        return 0;
    }
    if (vkResetFences(win->vk_dev, 1u, &f->fence) != VK_SUCCESS) {
        win->vk_frame_recording = 0;
        win->vk_frame_has_cmds = 0;
        win->staged_2d_vstart = 0u;
        win->staged_2d_istart = 0u;
        win->staged_2d_vcount = 0u;
        win->staged_2d_icount = 0u;
        win->staged_2d_cmd_len = 0u;
        f->vb2d_off = 0u;
        f->ib2d_off = 0u;
        win->vk_ready = 0;
        win->vk_lost = 1;
        return 0;
    }
    VkSubmitInfo si = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .waitSemaphoreCount = (wait_sem != VK_NULL_HANDLE) ? 1u : 0u,
        .pWaitSemaphores = (wait_sem != VK_NULL_HANDLE) ? &wait_sem : NULL,
        .pWaitDstStageMask = (wait_sem != VK_NULL_HANDLE) ? &wait_stage : NULL,
        .commandBufferCount = 1u,
        .pCommandBuffers = &f->cb,
        .signalSemaphoreCount = (sig_sem != VK_NULL_HANDLE) ? 1u : 0u,
        .pSignalSemaphores = (sig_sem != VK_NULL_HANDLE) ? &sig_sem : NULL,
    };
    VkResult sr = vkQueueSubmit(win->vk_queue, 1u, &si, f->fence);
    win->vk_frame_recording = 0;
    win->vk_frame_has_cmds = 0;
    if (sr != VK_SUCCESS) {
        win->vk_ready = 0;
        win->vk_lost = 1;
        return 0;
    }
    win->vk_submit_seq += 1u;
    f->submitted_seq = win->vk_submit_seq;
    win->staged_2d_vstart = 0u;
    win->staged_2d_istart = 0u;
    if (wait_now) {
        if (!vk_wait_frame_fence(win, fi)) return 0;
    }
    win->vk_frame_idx = (fi + 1u) % FLETCH_VK_FRAMES_IN_FLIGHT;
    return 1;
}

static int vk_flush_2d_internal(FLETCH_VK_WIN *win);

static int vk_drain_gpu(FLETCH_VK_WIN *win) {
    if (win->vk_dev == VK_NULL_HANDLE) return 0;
    int ok = 1;
    if (win->vk_ready && !win->vk_lost && win->staged_2d_icount > 0u) {
        if (!vk_flush_2d_internal(win)) ok = 0;
    }
    if (win->vk_frame_recording) {
        vk_end_active_rp(win);
        FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
        if (win->vk_frame_has_cmds && !win->vk_lost) {
            if (!vk_submit_frame_cb(win, VK_NULL_HANDLE, 0u, VK_NULL_HANDLE, 0)) ok = 0;
        } else {
            (void)vkEndCommandBuffer(f->cb);
            win->vk_frame_recording = 0;
            win->vk_frame_has_cmds = 0;
        }
    }
    VkResult wr = vkDeviceWaitIdle(win->vk_dev);
    if (wr == VK_ERROR_DEVICE_LOST) {
        win->vk_ready = 0;
        win->vk_lost = 1;
    }
    if (wr != VK_SUCCESS) {
        return 0;
    }
    for (uint32_t i = 0u; i < FLETCH_VK_FRAMES_IN_FLIGHT; i++) {
        if (win->vk_frames[i].cmd_pool != VK_NULL_HANDLE) {
            (void)vkResetCommandPool(win->vk_dev, win->vk_frames[i].cmd_pool, 0u);
        }
        vk_reclaim_frame(win, &win->vk_frames[i]);
    }
    if (win->vk_sc_img_seq != NULL && win->vk_sc_count > 0u) {
        memset(win->vk_sc_img_seq, 0, (size_t)win->vk_sc_count * sizeof(uint64_t));
    }
    win->staged_2d_vstart = 0u;
    win->staged_2d_istart = 0u;
    win->staged_2d_vcount = 0u;
    win->staged_2d_icount = 0u;
    win->staged_2d_cmd_len = 0u;
    return ok;
}

static inline void vk_invalidate_frame_descs(FLETCH_VK_WIN *win, FletchVkFrame *f) {
    f->env_cache_valid = 0u;
    f->ext_cache_valid = 0u;
    f->c3d_params_valid = 0u;
    if (f->s0_cache != NULL && f->s0_cache_cap > 0u) {
        memset(f->s0_cache, 0, f->s0_cache_cap * sizeof(FletchVkS0CacheEntry));
    }
    f->s0_cache_len = 0u;
    if (f->s1_cache != NULL && f->s1_cache_cap > 0u) {
        memset(f->s1_cache, 0, f->s1_cache_cap * sizeof(FletchVkS1CacheEntry));
    }
    f->s1_cache_len = 0u;
    win->vk_rp_ds_valid[0] = 0u;
    win->vk_rp_ds_valid[1] = 0u;
}

static void vk_init_arena_reserved(FLETCH_VK_WIN *win, FletchVkFrame *f) {
    VkDeviceSize sky_off = vk_align_up(4096u, win->vk_ubo_align);
    VkDeviceSize ubo_off = vk_align_up(sky_off + 1024u, win->vk_ubo_align);
    VkDeviceSize resv = vk_align_up(ubo_off + 512u, vk_max_align(16u, win->vk_ubo_align));
    memset(f->arena_ptr, 0, (size_t)resv);
    float *bptr = (float *)f->arena_ptr;
    for (size_t bi = 0u; bi < 64u; bi++) {
        bptr[bi * 16u + 0u] = 1.0f;
        bptr[bi * 16u + 5u] = 1.0f;
        bptr[bi * 16u + 10u] = 1.0f;
        bptr[bi * 16u + 15u] = 1.0f;
    }
    f->arena_sky_zero_off = sky_off;
    f->arena_ubo_zero_off = ubo_off;
    f->arena_reserved = resv;
    f->arena_off = resv;
    f->arena_zero_ready = 1u;
}

static int vk_arena_ensure_cap(FLETCH_VK_WIN *win, VkDeviceSize reserve_bytes) {
    if (vk_ensure_frame_cb(win) == VK_NULL_HANDLE) return 0;
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    VkDeviceSize sky_off = vk_align_up(4096u, win->vk_ubo_align);
    VkDeviceSize ubo_off = vk_align_up(sky_off + 1024u, win->vk_ubo_align);
    VkDeviceSize resv = vk_align_up(ubo_off + 512u, vk_max_align(16u, win->vk_ubo_align));
    VkDeviceSize base_off = (f->arena_zero_ready && f->arena_buf != VK_NULL_HANDLE) ? f->arena_off : resv;
    if (f->arena_buf == VK_NULL_HANDLE || f->arena_ptr == NULL || base_off > f->arena_cap || reserve_bytes > f->arena_cap - base_off) {
        VkDeviceSize next_cap = f->arena_cap >= (1024u * 1024u) ? f->arena_cap : (1024u * 1024u);
        VkDeviceSize need_raw = resv + reserve_bytes;
        if (need_raw < resv) return 0;
        VkDeviceSize need = vk_align_up(need_raw, 65536u);
        if (need < need_raw || need == 0u) return 0;
        while (next_cap < need) {
            if (next_cap > UINT64_MAX / 2u) { next_cap = need; break; }
            next_cap *= 2u;
        }
        VkBuffer nb = VK_NULL_HANDLE;
        VkDeviceMemory nm = VK_NULL_HANDLE;
        VkBufferUsageFlags usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        if (!vk_create_buffer(win, next_cap, usage,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &nb, &nm)) {
            return 0;
        }
        void *np = NULL;
        if (vkMapMemory(win->vk_dev, nm, 0u, next_cap, 0u, &np) != VK_SUCCESS || np == NULL) {
            vkDestroyBuffer(win->vk_dev, nb, NULL);
            vkFreeMemory(win->vk_dev, nm, NULL);
            return 0;
        }
        if (f->arena_buf != VK_NULL_HANDLE) {
            if (f->arena_ptr != NULL) vkUnmapMemory(win->vk_dev, f->arena_mem);
            vk_retire_buf(win, f, f->arena_buf, f->arena_mem);
        }
        f->arena_buf = nb;
        f->arena_mem = nm;
        f->arena_ptr = (uint8_t *)np;
        f->arena_cap = next_cap;
        f->arena_gen += 1u;
        vk_init_arena_reserved(win, f);
        vk_invalidate_frame_descs(win, f);
    } else if (!f->arena_zero_ready) {
        vk_init_arena_reserved(win, f);
    }
    return 1;
}

static int vk_arena_alloc(
    FLETCH_VK_WIN *win,
    VkDeviceSize size,
    VkDeviceSize align,
    VkBuffer *out_buf,
    VkDeviceSize *out_off,
    void **out_ptr
) {
    if (size == 0u) return 0;
    VkDeviceSize eff_align = vk_max_align(16u, align);
    if (!vk_arena_ensure_cap(win, size + eff_align)) return 0;
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    VkDeviceSize off = vk_align_up(f->arena_off, eff_align);
    *out_buf = f->arena_buf;
    *out_off = off;
    *out_ptr = f->arena_ptr + off;
    f->arena_off = off + size;
    return 1;
}

static int vk_inst_ensure_buf(FLETCH_VK_WIN *win, VkDeviceSize need_bytes) {
    if (vk_ensure_frame_cb(win) == VK_NULL_HANDLE) return 0;
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    VkDeviceSize min_win = vk_align_up(need_bytes > 65536u ? need_bytes : 65536u, win->vk_ssbo_align);
    if (f->inst_window == 0u) f->inst_window = 65536u;
    int need_grow_win = (min_win > f->inst_window);
    VkDeviceSize target_win = need_grow_win ? min_win : f->inst_window;
    VkDeviceSize off = vk_align_up(f->inst_off, win->vk_ssbo_align);
    if (f->inst_buf == VK_NULL_HANDLE || f->inst_ptr == NULL || need_grow_win ||
        off > f->inst_cap || target_win > f->inst_cap - off) {
        VkDeviceSize next_cap = f->inst_cap >= (262144u + target_win) ? f->inst_cap : (262144u + target_win);
        VkDeviceSize need_total = vk_align_up(target_win + 65536u, 65536u);
        while (next_cap < need_total) {
            if (next_cap > UINT64_MAX / 2u) { next_cap = need_total; break; }
            next_cap *= 2u;
        }
        VkBuffer nb = VK_NULL_HANDLE;
        VkDeviceMemory nm = VK_NULL_HANDLE;
        if (!vk_create_buffer(win, next_cap, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &nb, &nm)) {
            return 0;
        }
        void *np = NULL;
        if (vkMapMemory(win->vk_dev, nm, 0u, next_cap, 0u, &np) != VK_SUCCESS || np == NULL) {
            vkDestroyBuffer(win->vk_dev, nb, NULL);
            vkFreeMemory(win->vk_dev, nm, NULL);
            return 0;
        }
        if (f->inst_buf != VK_NULL_HANDLE) {
            if (f->inst_ptr != NULL) vkUnmapMemory(win->vk_dev, f->inst_mem);
            vk_retire_buf(win, f, f->inst_buf, f->inst_mem);
        }
        f->inst_buf = nb;
        f->inst_mem = nm;
        f->inst_ptr = (uint8_t *)np;
        f->inst_cap = next_cap;
        f->inst_window = target_win;
        f->inst_off = 0u;
        FLETCH_VK_TYPE(Instance3D) id0;
        memset(&id0, 0, sizeof(id0));
        id0.model[0] = 1.0f; id0.model[5] = 1.0f; id0.model[10] = 1.0f; id0.model[15] = 1.0f;
        id0.tint[0] = 1.0f; id0.tint[1] = 1.0f; id0.tint[2] = 1.0f; id0.tint[3] = 1.0f;
        memcpy(f->inst_ptr, &id0, sizeof(id0));
        f->inst_off = vk_align_up(sizeof(id0), win->vk_ssbo_align);
        if (f->s1_cache != NULL && f->s1_cache_cap > 0u) {
            memset(f->s1_cache, 0, f->s1_cache_cap * sizeof(FletchVkS1CacheEntry));
        }
        f->s1_cache_len = 0u;
        win->vk_rp_ds_valid[1] = 0u;
    }
    return 1;
}

static int vk_inst_alloc(FLETCH_VK_WIN *win, const void *src, VkDeviceSize nbytes, VkDeviceSize *out_off) {
    if (!vk_inst_ensure_buf(win, nbytes)) return 0;
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    VkDeviceSize off = vk_align_up(f->inst_off, win->vk_ssbo_align);
    memcpy(f->inst_ptr + off, src, (size_t)nbytes);
    *out_off = off;
    f->inst_off = off + nbytes;
    return 1;
}

static int vk_ensure_2d_ring_space(FLETCH_VK_WIN *win, size_t vbytes, size_t ibytes) {
    if (vk_ensure_frame_cb(win) == VK_NULL_HANDLE) return 0;
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    if (win->staged_2d_vcount == 0u) {
        f->vb2d_off = vk_align_up(f->vb2d_off, 16u);
        f->ib2d_off = vk_align_up(f->ib2d_off, 16u);
        win->staged_2d_vstart = f->vb2d_off;
        win->staged_2d_istart = f->ib2d_off;
    }
    if (vbytes > (size_t)UINT64_MAX - (size_t)f->vb2d_off || ibytes > (size_t)UINT64_MAX - (size_t)f->ib2d_off) {
        return 0;
    }
    if (f->vb2d_buf == VK_NULL_HANDLE || f->vb2d_ptr == NULL || f->vb2d_off + vbytes > f->vb2d_cap) {
        VkDeviceSize live_bytes = (f->vb2d_off >= win->staged_2d_vstart) ? (f->vb2d_off - win->staged_2d_vstart) : 0u;
        VkDeviceSize need = live_bytes + (VkDeviceSize)vbytes;
        VkDeviceSize next_cap = f->vb2d_cap >= (64u * 1024u) ? f->vb2d_cap : (64u * 1024u);
        while (next_cap < need) {
            if (next_cap > UINT64_MAX / 2u) { next_cap = need; break; }
            next_cap *= 2u;
        }
        VkBuffer nb = VK_NULL_HANDLE;
        VkDeviceMemory nm = VK_NULL_HANDLE;
        if (!vk_create_buffer(win, next_cap, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &nb, &nm)) {
            return 0;
        }
        void *np = NULL;
        if (vkMapMemory(win->vk_dev, nm, 0u, next_cap, 0u, &np) != VK_SUCCESS || np == NULL) {
            vkDestroyBuffer(win->vk_dev, nb, NULL);
            vkFreeMemory(win->vk_dev, nm, NULL);
            return 0;
        }
        if (live_bytes > 0u && f->vb2d_ptr != NULL) {
            memcpy(np, f->vb2d_ptr + win->staged_2d_vstart, (size_t)live_bytes);
        }
        if (f->vb2d_buf != VK_NULL_HANDLE) {
            if (f->vb2d_ptr != NULL) vkUnmapMemory(win->vk_dev, f->vb2d_mem);
            vk_retire_buf(win, f, f->vb2d_buf, f->vb2d_mem);
        }
        f->vb2d_buf = nb;
        f->vb2d_mem = nm;
        f->vb2d_ptr = (uint8_t *)np;
        f->vb2d_cap = next_cap;
        win->staged_2d_vstart = 0u;
        f->vb2d_off = live_bytes;
    }
    if (f->ib2d_buf == VK_NULL_HANDLE || f->ib2d_ptr == NULL || f->ib2d_off + ibytes > f->ib2d_cap) {
        VkDeviceSize live_bytes = (f->ib2d_off >= win->staged_2d_istart) ? (f->ib2d_off - win->staged_2d_istart) : 0u;
        VkDeviceSize need = live_bytes + (VkDeviceSize)ibytes;
        VkDeviceSize next_cap = f->ib2d_cap >= (32u * 1024u) ? f->ib2d_cap : (32u * 1024u);
        while (next_cap < need) {
            if (next_cap > UINT64_MAX / 2u) { next_cap = need; break; }
            next_cap *= 2u;
        }
        VkBuffer nb = VK_NULL_HANDLE;
        VkDeviceMemory nm = VK_NULL_HANDLE;
        if (!vk_create_buffer(win, next_cap, VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &nb, &nm)) {
            return 0;
        }
        void *np = NULL;
        if (vkMapMemory(win->vk_dev, nm, 0u, next_cap, 0u, &np) != VK_SUCCESS || np == NULL) {
            vkDestroyBuffer(win->vk_dev, nb, NULL);
            vkFreeMemory(win->vk_dev, nm, NULL);
            return 0;
        }
        if (live_bytes > 0u && f->ib2d_ptr != NULL) {
            memcpy(np, f->ib2d_ptr + win->staged_2d_istart, (size_t)live_bytes);
        }
        if (f->ib2d_buf != VK_NULL_HANDLE) {
            if (f->ib2d_ptr != NULL) vkUnmapMemory(win->vk_dev, f->ib2d_mem);
            vk_retire_buf(win, f, f->ib2d_buf, f->ib2d_mem);
        }
        f->ib2d_buf = nb;
        f->ib2d_mem = nm;
        f->ib2d_ptr = (uint8_t *)np;
        f->ib2d_cap = next_cap;
        win->staged_2d_istart = 0u;
        f->ib2d_off = live_bytes;
    }
    return 1;
}

static VkCommandBuffer vk_begin_once(FLETCH_VK_WIN *win) {
    if (win->vk_once_cb == VK_NULL_HANDLE || win->vk_once_fence == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    if (vkResetCommandBuffer(win->vk_once_cb, 0u) != VK_SUCCESS) return VK_NULL_HANDLE;
    VkCommandBufferBeginInfo bi = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    if (vkBeginCommandBuffer(win->vk_once_cb, &bi) != VK_SUCCESS) return VK_NULL_HANDLE;
    return win->vk_once_cb;
}

static int vk_end_once(FLETCH_VK_WIN *win, VkCommandBuffer cb) {
    if (vkEndCommandBuffer(cb) != VK_SUCCESS) return 0;
    VkSubmitInfo si = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1u,
        .pCommandBuffers = &cb,
    };
    if (win->vk_once_fence != VK_NULL_HANDLE && vkResetFences(win->vk_dev, 1u, &win->vk_once_fence) == VK_SUCCESS) {
        VkResult sr = vkQueueSubmit(win->vk_queue, 1u, &si, win->vk_once_fence);
        if (sr != VK_SUCCESS) {
            if (sr == VK_ERROR_DEVICE_LOST) {
                win->vk_ready = 0;
                win->vk_lost = 1;
            }
            return 0;
        }
        if (vkWaitForFences(win->vk_dev, 1u, &win->vk_once_fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
            if (vkDeviceWaitIdle(win->vk_dev) != VK_SUCCESS) {
                win->vk_ready = 0;
                win->vk_lost = 1;
                return 0;
            }
            return -1;
        }
        return 1;
    }
    VkResult sr2 = vkQueueSubmit(win->vk_queue, 1u, &si, VK_NULL_HANDLE);
    if (sr2 != VK_SUCCESS) {
        if (sr2 == VK_ERROR_DEVICE_LOST) {
            win->vk_ready = 0;
            win->vk_lost = 1;
        }
        return 0;
    }
    if (vkQueueWaitIdle(win->vk_queue) != VK_SUCCESS) {
        if (vkDeviceWaitIdle(win->vk_dev) != VK_SUCCESS) {
            win->vk_ready = 0;
            win->vk_lost = 1;
            return 0;
        }
        return -1;
    }
    return 1;
}

static void vk_transition_image_ex(
    VkCommandBuffer cb,
    VkImage img,
    VkImageAspectFlags aspect,
    uint32_t base_mip,
    uint32_t mip_count,
    VkImageLayout old_l,
    VkImageLayout new_l
) {
    if (old_l == new_l) return;
    VkPipelineStageFlags src_stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkPipelineStageFlags dst_stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkAccessFlags src_acc = VK_ACCESS_MEMORY_WRITE_BIT | VK_ACCESS_MEMORY_READ_BIT;
    VkAccessFlags dst_acc = VK_ACCESS_MEMORY_WRITE_BIT | VK_ACCESS_MEMORY_READ_BIT;
    if (old_l == VK_IMAGE_LAYOUT_UNDEFINED) {
        src_stage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        src_acc = 0u;
        if (new_l == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            dst_acc = VK_ACCESS_TRANSFER_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            dst_acc = VK_ACCESS_TRANSFER_READ_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            dst_acc = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            dst_acc = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            dst_acc = VK_ACCESS_SHADER_READ_BIT;
        }
    } else if (old_l == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
        src_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        src_acc = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        if (new_l == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            dst_acc = VK_ACCESS_SHADER_READ_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            dst_acc = VK_ACCESS_TRANSFER_READ_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            dst_acc = VK_ACCESS_TRANSFER_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
            dst_stage = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
            dst_acc = 0u;
        }
    } else if (old_l == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
        src_stage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        src_acc = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        if (new_l == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            dst_acc = VK_ACCESS_SHADER_READ_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            dst_acc = VK_ACCESS_TRANSFER_READ_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            dst_acc = VK_ACCESS_TRANSFER_WRITE_BIT;
        }
    } else if (old_l == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        src_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        src_acc = VK_ACCESS_TRANSFER_WRITE_BIT;
        if (new_l == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            dst_acc = VK_ACCESS_SHADER_READ_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            dst_acc = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            dst_acc = VK_ACCESS_TRANSFER_READ_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
            dst_stage = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
            dst_acc = 0u;
        }
    } else if (old_l == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
        src_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        src_acc = VK_ACCESS_TRANSFER_READ_BIT;
        if (new_l == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            dst_acc = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            dst_acc = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            dst_acc = VK_ACCESS_SHADER_READ_BIT;
        }
    } else if (old_l == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        src_stage = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        src_acc = VK_ACCESS_SHADER_READ_BIT;
        if (new_l == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            dst_acc = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            dst_acc = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            dst_acc = VK_ACCESS_TRANSFER_READ_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            dst_acc = VK_ACCESS_TRANSFER_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
            dst_stage = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
            dst_acc = 0u;
        }
    } else if (old_l == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
        src_stage = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
        src_acc = 0u;
        if (new_l == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            dst_acc = VK_ACCESS_TRANSFER_WRITE_BIT;
        } else if (new_l == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
            dst_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            dst_acc = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        }
    }
    VkImageMemoryBarrier bar = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .oldLayout = old_l,
        .newLayout = new_l,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = img,
        .subresourceRange = {
            .aspectMask = aspect,
            .baseMipLevel = base_mip,
            .levelCount = mip_count,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        },
        .srcAccessMask = src_acc,
        .dstAccessMask = dst_acc,
    };
    vkCmdPipelineBarrier(cb, src_stage, dst_stage, 0u, 0u, NULL, 0u, NULL, 1u, &bar);
}

static void vk_transition_image(
    VkCommandBuffer cb,
    VkImage img,
    VkImageLayout old_l,
    VkImageLayout new_l
) {
    vk_transition_image_ex(cb, img, VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, old_l, new_l);
}

static uint32_t vk_aniso_bucket(uint32_t aniso) {
    if (aniso >= 16u) return 4u;
    if (aniso >= 8u) return 3u;
    if (aniso >= 4u) return 2u;
    if (aniso >= 2u) return 1u;
    return 0u;
}

static VkSampler vk_tex_sampler(FLETCH_VK_WIN *win, const FletchVkTexSlot *slot) {
    uint32_t fi = (slot->filter <= 2u) ? (uint32_t)slot->filter : 1u;
    uint32_t wi = (uint32_t)(slot->wrap & 1u);
    uint32_t ab = slot->aniso <= 4u ? (uint32_t)slot->aniso : 0u;
    return win->vk_samplers[(fi * 2u + wi) * 5u + ab];
}

static void vk_write_tex_desc_2d(FLETCH_VK_WIN *win, VkDescriptorSet ds, const FletchVkTexSlot *slot) {
    VkDescriptorBufferInfo dbi = {
        .buffer = win->vk_dummy_ubo,
        .offset = 0u,
        .range = 512u,
    };
    VkDescriptorImageInfo dii = {
        .sampler = vk_tex_sampler(win, slot),
        .imageView = slot->view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    VkWriteDescriptorSet writes[2] = {
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = ds,
            .dstBinding = 0u,
            .descriptorCount = 1u,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
            .pBufferInfo = &dbi,
        },
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = ds,
            .dstBinding = 1u,
            .descriptorCount = 1u,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo = &dii,
        },
    };
    vkUpdateDescriptorSets(win->vk_dev, 2u, writes, 0u, NULL);
}

static int vk_alloc_tex_desc(FLETCH_VK_WIN *win, FletchVkTexSlot *slot) {
    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = win->vk_desc_pool,
        .descriptorSetCount = 1u,
        .pSetLayouts = &win->vk_dsl,
    };
    if (vkAllocateDescriptorSets(win->vk_dev, &dsai, &slot->desc) != VK_SUCCESS) return 0;
    vk_write_tex_desc_2d(win, slot->desc, slot);
    return 1;
}

static int vk_replace_tex_desc_deferred(FLETCH_VK_WIN *win, FletchVkTexSlot *slot) {
    VkDescriptorSet new_ds = VK_NULL_HANDLE;
    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = win->vk_desc_pool,
        .descriptorSetCount = 1u,
        .pSetLayouts = &win->vk_dsl,
    };
    if (vkAllocateDescriptorSets(win->vk_dev, &dsai, &new_ds) != VK_SUCCESS || new_ds == VK_NULL_HANDLE) {
        return 0;
    }
    vk_write_tex_desc_2d(win, new_ds, slot);
    VkDescriptorSet old_ds = slot->desc;
    slot->desc = new_ds;
    if (old_ds != VK_NULL_HANDLE) {
        if (vk_ensure_frame_cb(win) != VK_NULL_HANDLE) {
            vk_retire_desc(win, &win->vk_frames[win->vk_frame_idx], old_ds);
        } else {
            VkResult wr = vkDeviceWaitIdle(win->vk_dev);
            if (wr == VK_SUCCESS) {
                vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, 1u, &old_ds);
            } else if (wr == VK_ERROR_DEVICE_LOST) {
                win->vk_ready = 0;
                win->vk_lost = 1;
            }
        }
    }
    return 1;
}

static int vk_upload_tex_region(
    FLETCH_VK_WIN *win,
    FletchVkTexSlot *slot,
    uint32_t x,
    uint32_t y,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
) {
    if (rgba == NULL || w == 0u || h == 0u) return 0;
    uint64_t px = (uint64_t)w * (uint64_t)h;
    uint64_t max_px = (uint64_t)SIZE_MAX / 4u;
    if (px > max_px) return 0;
    size_t need = (size_t)(px * 4u);
    if (len < need || x > slot->width || w > slot->width - x || y > slot->height || h > slot->height - y) return 0;

    if (win->vk_ready) {
        if (!vk_flush_2d_internal(win)) return 0;
        vk_end_active_rp(win);
        VkBuffer stg_buf = VK_NULL_HANDLE;
        VkDeviceSize stg_off = 0u;
        void *stg_ptr = NULL;
        if (!vk_arena_alloc(win, (VkDeviceSize)need, win->vk_copy_align, &stg_buf, &stg_off, &stg_ptr)) {
            return 0;
        }
        memcpy(stg_ptr, rgba, need);
        VkCommandBuffer cb = vk_ensure_frame_cb(win);
        if (cb == VK_NULL_HANDLE) return 0;
        vk_transition_image(cb, slot->image, slot->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkBufferImageCopy region = {
            .bufferOffset = stg_off,
            .imageSubresource = {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = 0u,
                .baseArrayLayer = 0u,
                .layerCount = 1u,
            },
            .imageOffset = { .x = (int32_t)x, .y = (int32_t)y, .z = 0 },
            .imageExtent = { .width = w, .height = h, .depth = 1u },
        };
        vkCmdCopyBufferToImage(cb, stg_buf, slot->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &region);
        if (slot->mip_levels > 1u) {
            int32_t mw = (int32_t)slot->width;
            int32_t mh = (int32_t)slot->height;
            for (uint32_t lv = 1u; lv < slot->mip_levels; lv++) {
                vk_transition_image_ex(cb, slot->image, VK_IMAGE_ASPECT_COLOR_BIT, lv - 1u, 1u,
                    VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
                vk_transition_image_ex(cb, slot->image, VK_IMAGE_ASPECT_COLOR_BIT, lv, 1u,
                    slot->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
                int32_t nw = mw > 1 ? mw / 2 : 1;
                int32_t nh = mh > 1 ? mh / 2 : 1;
                VkImageBlit blit = {
                    .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = lv - 1u, .baseArrayLayer = 0u, .layerCount = 1u },
                    .srcOffsets = { { 0, 0, 0 }, { mw, mh, 1 } },
                    .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = lv, .baseArrayLayer = 0u, .layerCount = 1u },
                    .dstOffsets = { { 0, 0, 0 }, { nw, nh, 1 } },
                };
                vkCmdBlitImage(cb, slot->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, slot->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &blit, VK_FILTER_LINEAR);
                vk_transition_image_ex(cb, slot->image, VK_IMAGE_ASPECT_COLOR_BIT, lv - 1u, 1u,
                    VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                mw = nw; mh = nh;
            }
            vk_transition_image_ex(cb, slot->image, VK_IMAGE_ASPECT_COLOR_BIT, slot->mip_levels - 1u, 1u,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        } else {
            vk_transition_image(cb, slot->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        slot->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        win->vk_frame_has_cmds = 1;
        return 1;
    }

    // Sync init path only (when !vk_ready, e.g. vk_white)
    VkBuffer init_stg = VK_NULL_HANDLE;
    VkDeviceMemory init_mem = VK_NULL_HANDLE;
    if (!vk_create_buffer(win, (VkDeviceSize)need, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &init_stg, &init_mem)) {
        return 0;
    }
    void *ptr = NULL;
    if (vkMapMemory(win->vk_dev, init_mem, 0u, (VkDeviceSize)need, 0u, &ptr) != VK_SUCCESS || ptr == NULL) {
        vkDestroyBuffer(win->vk_dev, init_stg, NULL);
        vkFreeMemory(win->vk_dev, init_mem, NULL);
        return 0;
    }
    memcpy(ptr, rgba, need);
    vkUnmapMemory(win->vk_dev, init_mem);
    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) {
        vkDestroyBuffer(win->vk_dev, init_stg, NULL);
        vkFreeMemory(win->vk_dev, init_mem, NULL);
        return 0;
    }
    vk_transition_image(cb, slot->image, slot->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy region = {
        .bufferOffset = 0u,
        .imageSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
        .imageOffset = { .x = (int32_t)x, .y = (int32_t)y, .z = 0 },
        .imageExtent = { .width = w, .height = h, .depth = 1u },
    };
    vkCmdCopyBufferToImage(cb, init_stg, slot->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &region);
    vk_transition_image(cb, slot->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    int sub_ok = vk_end_once(win, cb);
    vkDestroyBuffer(win->vk_dev, init_stg, NULL);
    vkFreeMemory(win->vk_dev, init_mem, NULL);
    if (sub_ok != 0) slot->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    return sub_ok > 0 ? 1 : 0;
}


typedef struct FletchVkSpvCacheEntry {
    uint64_t hash;
    size_t src_len;
    int kind;
    int opt;
    char *src;
    uint32_t *spv;
    size_t spv_bytes;
} FletchVkSpvCacheEntry;

#define FLETCH_VK_SPV_CACHE_CAP 64u
static pthread_mutex_t g_vk_spv_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t g_vk_spv_atexit_once = PTHREAD_ONCE_INIT;
static FletchVkSpvCacheEntry g_vk_spv_cache[FLETCH_VK_SPV_CACHE_CAP];
static size_t g_vk_spv_cache_len = 0u;

static void vk_spv_cache_cleanup(void) {
    (void)pthread_mutex_lock(&g_vk_spv_mu);
    for (size_t i = 0u; i < g_vk_spv_cache_len; i++) {
        free(g_vk_spv_cache[i].src);
        free(g_vk_spv_cache[i].spv);
        g_vk_spv_cache[i].src = NULL;
        g_vk_spv_cache[i].spv = NULL;
    }
    g_vk_spv_cache_len = 0u;
    (void)pthread_mutex_unlock(&g_vk_spv_mu);
}

static void vk_spv_cache_register_atexit(void) {
    (void)atexit(vk_spv_cache_cleanup);
}

static uint64_t vk_hash_bytes64(const char *data, size_t len, uint64_t seed) {
    uint64_t h = seed;
    for (size_t i = 0u; i < len; i++) {
        h ^= (uint64_t)(uint8_t)data[i];
        h *= 0x100000001b3ULL;
    }
    return h;
}

static VkShaderModule vk_compile_glsl_cached(
    FLETCH_VK_WIN *win,
    shaderc_compiler_t comp,
    const char *src,
    size_t len,
    shaderc_shader_kind kind,
    const char *filename
) {
    int opt = (win->vk_shaderc_opts != NULL) ? 1 : 0;
    uint64_t h = vk_hash_bytes64(src, len, 0xcbf29ce484222325ULL ^ ((uint64_t)(uint32_t)kind << 1) ^ (uint64_t)opt);
    (void)pthread_mutex_lock(&g_vk_spv_mu);
    for (size_t i = 0u; i < g_vk_spv_cache_len; i++) {
        const FletchVkSpvCacheEntry *e = &g_vk_spv_cache[i];
        if (e->hash == h && e->src_len == len && e->kind == (int)kind && e->opt == opt &&
            memcmp(e->src, src, len) == 0) {
            VkShaderModuleCreateInfo smci = {
                .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                .codeSize = e->spv_bytes,
                .pCode = e->spv,
            };
            VkShaderModule mod = VK_NULL_HANDLE;
            if (vkCreateShaderModule(win->vk_dev, &smci, NULL, &mod) != VK_SUCCESS) mod = VK_NULL_HANDLE;
            (void)pthread_mutex_unlock(&g_vk_spv_mu);
            return mod;
        }
    }
    (void)pthread_mutex_unlock(&g_vk_spv_mu);

    shaderc_compilation_result_t res = shaderc_compile_into_spv(comp, src, len, kind, filename, "main", win->vk_shaderc_opts);
    if (res == NULL || shaderc_result_get_compilation_status(res) != shaderc_compilation_status_success) {
        if (res != NULL) shaderc_result_release(res);
        return VK_NULL_HANDLE;
    }
    size_t spv_bytes = shaderc_result_get_length(res);
    const char *spv_ptr = shaderc_result_get_bytes(res);
    VkShaderModuleCreateInfo smci = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = spv_bytes,
        .pCode = (const uint32_t *)spv_ptr,
    };
    VkShaderModule mod = VK_NULL_HANDLE;
    if (vkCreateShaderModule(win->vk_dev, &smci, NULL, &mod) != VK_SUCCESS) mod = VK_NULL_HANDLE;

    if (spv_bytes > 0u && (spv_bytes & 3u) == 0u && len > 0u && len <= 262144u) {
        (void)pthread_once(&g_vk_spv_atexit_once, vk_spv_cache_register_atexit);
        (void)pthread_mutex_lock(&g_vk_spv_mu);
        if (g_vk_spv_cache_len < FLETCH_VK_SPV_CACHE_CAP) {
            int dup = 0;
            for (size_t i = 0u; i < g_vk_spv_cache_len; i++) {
                const FletchVkSpvCacheEntry *e = &g_vk_spv_cache[i];
                if (e->hash == h && e->src_len == len && e->kind == (int)kind && e->opt == opt &&
                    memcmp(e->src, src, len) == 0) { dup = 1; break; }
            }
            if (!dup) {
                char *sc = malloc(len);
                uint32_t *bc = malloc(spv_bytes);
                if (sc != NULL && bc != NULL) {
                    memcpy(sc, src, len);
                    memcpy(bc, spv_ptr, spv_bytes);
                    FletchVkSpvCacheEntry *dst = &g_vk_spv_cache[g_vk_spv_cache_len++];
                    dst->hash = h;
                    dst->src_len = len;
                    dst->kind = (int)kind;
                    dst->opt = opt;
                    dst->src = sc;
                    dst->spv = bc;
                    dst->spv_bytes = spv_bytes;
                } else {
                    free(sc);
                    free(bc);
                }
            }
        }
        (void)pthread_mutex_unlock(&g_vk_spv_mu);
    }
    shaderc_result_release(res);
    return mod;
}

static VkShaderModule vk_compile_glsl(FLETCH_VK_WIN *win, shaderc_compiler_t comp, const char *src, shaderc_shader_kind kind) {
    return vk_compile_glsl_cached(win, comp, src, strlen(src), kind, "fletch.glsl");
}

static VkPipelineColorBlendAttachmentState vk_blend_state(uint32_t mode) {
    if (mode == 4u) { // Opaque (blending disabled)
        return (VkPipelineColorBlendAttachmentState){
            .blendEnable = VK_FALSE,
            .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
        };
    }
    if (mode == 7u) { // NoColorWrite (stencil mask write)
        return (VkPipelineColorBlendAttachmentState){
            .blendEnable = VK_FALSE,
            .colorWriteMask = 0u,
        };
    }
    VkPipelineColorBlendAttachmentState b = {
        .blendEnable = VK_TRUE,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    if (mode == 1u) { // Additive
        b.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    } else if (mode == 2u) { // Multiply
        b.srcColorBlendFactor = VK_BLEND_FACTOR_DST_COLOR;
        b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    } else if (mode == 3u) { // Premultiplied
        b.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    } else if (mode == 5u) { // Screen
        b.srcColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
        b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    } else if (mode == 6u) { // Subtract
        b.colorBlendOp = VK_BLEND_OP_REVERSE_SUBTRACT;
        b.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    } else { // Alpha
        b.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    }
    return b;
}

static void vk_fill_stencil_state(VkPipelineDepthStencilStateCreateInfo *ds, uint32_t stencil_mode) {
    if (stencil_mode == 0u || stencil_mode > 4u) {
        ds->stencilTestEnable = VK_FALSE;
        return;
    }
    static const VkCompareOp cmps[4] = {
        VK_COMPARE_OP_ALWAYS,    // 1: MaskWrite
        VK_COMPARE_OP_EQUAL,     // 2: TestEq
        VK_COMPARE_OP_NOT_EQUAL, // 3: TestNeq
        VK_COMPARE_OP_NOT_EQUAL, // 4: TestNeqWrite
    };
    static const VkStencilOp pass_ops[4] = {
        VK_STENCIL_OP_REPLACE,
        VK_STENCIL_OP_KEEP,
        VK_STENCIL_OP_KEEP,
        VK_STENCIL_OP_REPLACE,
    };
    static const uint32_t wmasks[4] = { 0xFFu, 0x00u, 0x00u, 0xFFu };
    uint32_t idx = stencil_mode - 1u;
    VkStencilOpState st = {
        .failOp = VK_STENCIL_OP_KEEP,
        .passOp = pass_ops[idx],
        .depthFailOp = VK_STENCIL_OP_KEEP,
        .compareOp = cmps[idx],
        .compareMask = 0xFFu,
        .writeMask = wmasks[idx],
        .reference = 0u,
    };
    ds->stencilTestEnable = VK_TRUE;
    ds->front = st;
    ds->back = st;
}

static VkImageView vk_create_image_view_2d(FLETCH_VK_WIN *win, VkImage img, VkFormat fmt, VkImageAspectFlags aspect) {
    VkImageViewCreateInfo ivci = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = img,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = fmt,
        .subresourceRange = {
            .aspectMask = aspect,
            .baseMipLevel = 0u,
            .levelCount = 1u,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        },
    };
    VkImageView v = VK_NULL_HANDLE;
    if (vkCreateImageView(win->vk_dev, &ivci, NULL, &v) != VK_SUCCESS) return VK_NULL_HANDLE;
    return v;
}

static VkRenderPass vk_create_rp_fmt(FLETCH_VK_WIN *win, VkFormat color_fmt, int load_existing, VkSampleCountFlagBits samples) {
    VkAttachmentDescription atts[2] = {
        {
            .format = color_fmt,
            .samples = samples,
            .loadOp = load_existing ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = load_existing ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        },
        {
            .format = win->vk_depth_fmt,
            .samples = samples,
            .loadOp = load_existing ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .stencilLoadOp = load_existing ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE,
            .initialLayout = load_existing ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        },
    };
    VkAttachmentReference col_ref = { .attachment = 0u, .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkAttachmentReference dep_ref = { .attachment = 1u, .layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
    VkSubpassDescription sub = {
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .colorAttachmentCount = 1u,
        .pColorAttachments = &col_ref,
        .pDepthStencilAttachment = &dep_ref,
    };
    VkPipelineStageFlags stages = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
        VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkAccessFlags acc = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
        VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
        VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
    VkSubpassDependency deps[2] = {
        {
            .srcSubpass = VK_SUBPASS_EXTERNAL,
            .dstSubpass = 0u,
            .srcStageMask = stages,
            .dstStageMask = stages,
            .srcAccessMask = acc,
            .dstAccessMask = acc,
            .dependencyFlags = 0u,
        },
        {
            .srcSubpass = 0u,
            .dstSubpass = VK_SUBPASS_EXTERNAL,
            .srcStageMask = stages,
            .dstStageMask = stages,
            .srcAccessMask = acc,
            .dstAccessMask = acc,
            .dependencyFlags = 0u,
        },
    };
    VkRenderPassCreateInfo rpci = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 2u,
        .pAttachments = atts,
        .subpassCount = 1u,
        .pSubpasses = &sub,
        .dependencyCount = 2u,
        .pDependencies = deps,
    };
    VkRenderPass rp = VK_NULL_HANDLE;
    (void)vkCreateRenderPass(win->vk_dev, &rpci, NULL, &rp);
    return rp;
}

static VkRenderPass vk_create_rp_ex(FLETCH_VK_WIN *win, int load_existing, VkSampleCountFlagBits samples) {
    return vk_create_rp_fmt(win, VK_FORMAT_R8G8B8A8_UNORM, load_existing, samples);
}

static VkRenderPass vk_create_rp(FLETCH_VK_WIN *win, int load_existing) {
    return vk_create_rp_ex(win, load_existing, VK_SAMPLE_COUNT_1_BIT);
}

static VkRenderPass vk_create_depth_only_rp(FLETCH_VK_WIN *win, VkFormat fmt, int load_existing) {
    int has_st = (fmt == VK_FORMAT_D32_SFLOAT_S8_UINT || fmt == VK_FORMAT_D24_UNORM_S8_UINT);
    VkAttachmentDescription att = {
        .format = fmt,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = load_existing ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = has_st ? (load_existing ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR) : VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = has_st ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = load_existing ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
        .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
    };
    VkAttachmentReference dep_ref = { .attachment = 0u, .layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
    VkSubpassDescription sub = {
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .colorAttachmentCount = 0u,
        .pColorAttachments = NULL,
        .pDepthStencilAttachment = &dep_ref,
    };
    VkSubpassDependency deps[2] = {
        {
            .srcSubpass = VK_SUBPASS_EXTERNAL,
            .dstSubpass = 0u,
            .srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
            .srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            .dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            .dependencyFlags = 0u,
        },
        {
            .srcSubpass = 0u,
            .dstSubpass = VK_SUBPASS_EXTERNAL,
            .srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            .srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            .dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT,
            .dependencyFlags = 0u,
        },
    };
    VkRenderPassCreateInfo rpci = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 1u,
        .pAttachments = &att,
        .subpassCount = 1u,
        .pSubpasses = &sub,
        .dependencyCount = 2u,
        .pDependencies = deps,
    };
    VkRenderPass rp = VK_NULL_HANDLE;
    (void)vkCreateRenderPass(win->vk_dev, &rpci, NULL, &rp);
    return rp;
}

static VkRenderPass vk_create_shadow_rp(FLETCH_VK_WIN *win, int load_existing) {
    return vk_create_depth_only_rp(win, VK_FORMAT_D32_SFLOAT, load_existing);
}

static VkPipeline vk_create_pipeline_ex2(
    FLETCH_VK_WIN *win,
    VkShaderModule vs,
    VkShaderModule fs,
    int is_3d,
    int no_vertex,
    int has_color,
    uint32_t blend_mode,
    VkSampleCountFlagBits samples,
    VkPipelineLayout layout,
    VkRenderPass rp,
    VkBool32 depth_test,
    VkBool32 depth_write,
    VkCompareOp depth_cmp,
    VkCullModeFlags cull_mode,
    int uses_tangent,
    int is_skinned
) {
    VkPipelineShaderStageCreateInfo stages[2];
    uint32_t stage_count = 0u;
    stages[stage_count++] = (VkPipelineShaderStageCreateInfo){
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = VK_SHADER_STAGE_VERTEX_BIT,
        .module = vs,
        .pName = "main",
    };
    if (fs != VK_NULL_HANDLE) {
        stages[stage_count++] = (VkPipelineShaderStageCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
            .module = fs,
            .pName = "main",
        };
    }
    VkVertexInputBindingDescription binds[3];
    uint32_t bind_count = 0u;
    VkVertexInputAttributeDescription attrs_2d[3] = {
        { .location = 0u, .binding = 0u, .format = VK_FORMAT_R32G32_SFLOAT, .offset = 0u },
        { .location = 1u, .binding = 0u, .format = VK_FORMAT_R32G32_SFLOAT, .offset = 8u },
        { .location = 2u, .binding = 0u, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = 16u },
    };
    VkVertexInputAttributeDescription attrs_3d[7];
    uint32_t attr_count = 0u;
    int with_t = (is_3d && !no_vertex && uses_tangent);
    int with_s = (is_3d && !no_vertex && is_skinned);
    if (!no_vertex) {
        binds[bind_count++] = (VkVertexInputBindingDescription){
            .binding = 0u,
            .stride = is_3d ? (uint32_t)sizeof(FLETCH_VK_TYPE(Vertex3D)) : (uint32_t)sizeof(FLETCH_VK_TYPE(Vertex2D)),
            .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
        };
        if (is_3d) {
            attrs_3d[attr_count++] = (VkVertexInputAttributeDescription){ .location = 0u, .binding = 0u, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = 0u };
            attrs_3d[attr_count++] = (VkVertexInputAttributeDescription){ .location = 1u, .binding = 0u, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = 12u };
            attrs_3d[attr_count++] = (VkVertexInputAttributeDescription){ .location = 2u, .binding = 0u, .format = VK_FORMAT_R32G32_SFLOAT, .offset = 24u };
            attrs_3d[attr_count++] = (VkVertexInputAttributeDescription){ .location = 3u, .binding = 0u, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = 32u };
            if (with_t) {
                binds[bind_count++] = (VkVertexInputBindingDescription){ .binding = 1u, .stride = 16u, .inputRate = VK_VERTEX_INPUT_RATE_VERTEX };
                attrs_3d[attr_count++] = (VkVertexInputAttributeDescription){ .location = 9u, .binding = 1u, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = 0u };
            }
            if (with_s) {
                binds[bind_count++] = (VkVertexInputBindingDescription){ .binding = 2u, .stride = 20u, .inputRate = VK_VERTEX_INPUT_RATE_VERTEX };
                attrs_3d[attr_count++] = (VkVertexInputAttributeDescription){ .location = 10u, .binding = 2u, .format = VK_FORMAT_R8G8B8A8_UINT, .offset = 0u };
                attrs_3d[attr_count++] = (VkVertexInputAttributeDescription){ .location = 11u, .binding = 2u, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = 4u };
            }
        } else {
            attr_count = 3u;
        }
    }
    VkPipelineVertexInputStateCreateInfo vi = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = bind_count,
        .pVertexBindingDescriptions = no_vertex ? NULL : binds,
        .vertexAttributeDescriptionCount = attr_count,
        .pVertexAttributeDescriptions = no_vertex ? NULL : (is_3d ? attrs_3d : attrs_2d),
    };
    VkPipelineInputAssemblyStateCreateInfo ia = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    VkPipelineViewportStateCreateInfo vp = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1u,
        .scissorCount = 1u,
    };
    VkPipelineRasterizationStateCreateInfo rs = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = is_3d ? cull_mode : VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    VkPipelineMultisampleStateCreateInfo ms = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = samples,
    };
    VkPipelineDepthStencilStateCreateInfo ds = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = depth_test,
        .depthWriteEnable = depth_write,
        .depthCompareOp = depth_cmp,
    };
    VkPipelineColorBlendAttachmentState ba = vk_blend_state(blend_mode);
    VkPipelineColorBlendStateCreateInfo cb = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = has_color ? 1u : 0u,
        .pAttachments = has_color ? &ba : NULL,
    };
    VkDynamicState dyns[3] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_STENCIL_REFERENCE };
    VkPipelineDynamicStateCreateInfo dy = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 3u,
        .pDynamicStates = dyns,
    };
    VkGraphicsPipelineCreateInfo pci = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = stage_count,
        .pStages = stages,
        .pVertexInputState = &vi,
        .pInputAssemblyState = &ia,
        .pViewportState = &vp,
        .pRasterizationState = &rs,
        .pMultisampleState = &ms,
        .pDepthStencilState = &ds,
        .pColorBlendState = &cb,
        .pDynamicState = &dy,
        .layout = layout,
        .renderPass = rp,
        .subpass = 0u,
    };
    VkPipeline pipe = VK_NULL_HANDLE;
    (void)vkCreateGraphicsPipelines(win->vk_dev, win->vk_pipe_cache, 1u, &pci, NULL, &pipe);
    return pipe;
}

static VkPipeline vk_create_pipeline_tang(
    FLETCH_VK_WIN *win,
    VkShaderModule vs,
    VkShaderModule fs,
    int is_3d,
    int no_vertex,
    int has_color,
    uint32_t blend_mode,
    VkSampleCountFlagBits samples,
    VkPipelineLayout layout,
    VkRenderPass rp,
    VkBool32 depth_test,
    VkBool32 depth_write,
    VkCompareOp depth_cmp,
    VkCullModeFlags cull_mode,
    int uses_tangent
) {
    return vk_create_pipeline_ex2(win, vs, fs, is_3d, no_vertex, has_color, blend_mode, samples, layout, rp, depth_test, depth_write, depth_cmp, cull_mode, uses_tangent, 0);
}

static VkPipeline vk_create_pipeline_ex(
    FLETCH_VK_WIN *win,
    VkShaderModule vs,
    VkShaderModule fs,
    int is_3d,
    int no_vertex,
    int has_color,
    uint32_t blend_mode,
    VkSampleCountFlagBits samples,
    VkPipelineLayout layout,
    VkRenderPass rp,
    VkBool32 depth_test,
    VkBool32 depth_write,
    VkCompareOp depth_cmp,
    VkCullModeFlags cull_mode
) {
    return vk_create_pipeline_tang(win, vs, fs, is_3d, no_vertex, has_color, blend_mode, samples, layout, rp, depth_test, depth_write, depth_cmp, cull_mode, 0);
}

static VkPipeline vk_create_pipeline(FLETCH_VK_WIN *win, VkShaderModule vs, VkShaderModule fs, int is_3d, uint32_t blend_mode) {
    return vk_create_pipeline_ex(
        win, vs, fs, is_3d, 0, 1, blend_mode, VK_SAMPLE_COUNT_1_BIT,
        is_3d ? win->vk_pipe_layout_3d : win->vk_pipe_layout,
        win->vk_rp_load,
        is_3d ? VK_TRUE : VK_FALSE,
        is_3d ? VK_TRUE : VK_FALSE,
        VK_COMPARE_OP_LESS,
        VK_CULL_MODE_NONE
    );
}

static int vk_ensure_skin_vs(FLETCH_VK_WIN *win) {
    if (win->vk_vs3_skin_inst != VK_NULL_HANDLE) return 1;
    if (win->vk_shaderc == NULL) return 0;
    win->vk_vs3_skin_inst = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVs3DSkinInst, shaderc_glsl_vertex_shader);
    return win->vk_vs3_skin_inst != VK_NULL_HANDLE;
}

static int vk_ensure_skin_shadow_pipe(FLETCH_VK_WIN *win) {
    if (win->vk_pipe_shadow_skin_inst != VK_NULL_HANDLE) return 1;
    if (win->vk_rp_shadow_load == VK_NULL_HANDLE || win->vk_shaderc == NULL) return 0;
    VkShaderModule vsshsi = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVsShadowSkinInst, shaderc_glsl_vertex_shader);
    if (vsshsi == VK_NULL_HANDLE) return 0;
    win->vk_pipe_shadow_skin_inst = vk_create_pipeline_ex2(win, vsshsi, VK_NULL_HANDLE, 1, 0, 0, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_shadow_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE, 0, 1);
    vkDestroyShaderModule(win->vk_dev, vsshsi, NULL);
    return win->vk_pipe_shadow_skin_inst != VK_NULL_HANDLE;
}

static VkPipeline vk_get_or_create_skin_3d_pipe(FLETCH_VK_WIN *win, uint32_t bm, int is_hdr, int is_msaa) {
    if (bm >= 4u || !vk_ensure_skin_vs(win) || win->vk_fs3 == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    VkPipeline *slot = NULL;
    VkRenderPass rp = VK_NULL_HANDLE;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    if (is_hdr) {
        if (!win->vk_hdr_ok) return VK_NULL_HANDLE;
        if (is_msaa) {
            if (win->vk_msaa_max <= VK_SAMPLE_COUNT_1_BIT || win->vk_rp_hdr_msaa_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
            slot = &win->vk_pipe3d_skin_inst_msaa_hdr[bm];
            rp = win->vk_rp_hdr_msaa_load;
            samples = win->vk_msaa_max;
        } else {
            if (win->vk_rp_hdr_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
            slot = &win->vk_pipe3d_skin_inst_hdr[bm];
            rp = win->vk_rp_hdr_load;
            samples = VK_SAMPLE_COUNT_1_BIT;
        }
    } else if (is_msaa) {
        if (win->vk_msaa_max <= VK_SAMPLE_COUNT_1_BIT || win->vk_rp_msaa_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
        slot = &win->vk_pipe3d_skin_inst_msaa[bm];
        rp = win->vk_rp_msaa_load;
        samples = win->vk_msaa_max;
    } else {
        if (win->vk_rp_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
        slot = &win->vk_pipe3d_skin_inst[bm];
        rp = win->vk_rp_load;
        samples = VK_SAMPLE_COUNT_1_BIT;
    }
    if (*slot == VK_NULL_HANDLE) {
        *slot = vk_create_pipeline_ex2(win, win->vk_vs3_skin_inst, win->vk_fs3, 1, 0, 1, bm, samples, win->vk_pipe_layout_3d, rp, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE, 0, 1);
    }
    return *slot;
}

static VkPipeline vk_ensure_c3d_shadow_pipe(FLETCH_VK_WIN *win, FletchVkShader3DSlot *cs, int has_inst) {
    if (cs == NULL || !cs->alive || win->vk_rp_shadow_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    VkPipeline *slot = has_inst ? &cs->pipe_shadow_inst : &cs->pipe_shadow;
    VkShaderModule vs = has_inst ? cs->vsi_mod : cs->vs_mod;
    if (*slot == VK_NULL_HANDLE && vs != VK_NULL_HANDLE) {
        *slot = vk_create_pipeline_tang(win, vs, VK_NULL_HANDLE, 1, 0, 0, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_shadow_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE, (int)cs->uses_tangent);
    }
    return *slot;
}

static VkPipeline vk_ensure_c3d_pipe(FLETCH_VK_WIN *win, FletchVkShader3DSlot *cs, uint32_t bm, int has_inst, int is_hdr, int is_msaa) {
    if (cs == NULL || !cs->alive || bm >= 4u || cs->fs_mod == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    VkShaderModule vs = has_inst ? cs->vsi_mod : cs->vs_mod;
    if (vs == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    VkPipeline *slot = NULL;
    VkRenderPass rp = VK_NULL_HANDLE;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    if (is_hdr) {
        if (!win->vk_hdr_ok) return VK_NULL_HANDLE;
        if (is_msaa) {
            if (win->vk_msaa_max <= VK_SAMPLE_COUNT_1_BIT || win->vk_rp_hdr_msaa_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
            slot = has_inst ? &cs->pipes_inst_msaa_hdr[bm] : &cs->pipes_msaa_hdr[bm];
            rp = win->vk_rp_hdr_msaa_load;
            samples = win->vk_msaa_max;
        } else {
            if (win->vk_rp_hdr_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
            slot = has_inst ? &cs->pipes_inst_hdr[bm] : &cs->pipes_hdr[bm];
            rp = win->vk_rp_hdr_load;
            samples = VK_SAMPLE_COUNT_1_BIT;
        }
    } else if (is_msaa) {
        if (win->vk_msaa_max <= VK_SAMPLE_COUNT_1_BIT || win->vk_rp_msaa_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
        slot = has_inst ? &cs->pipes_inst_msaa[bm] : &cs->pipes_msaa[bm];
        rp = win->vk_rp_msaa_load;
        samples = win->vk_msaa_max;
    } else {
        if (win->vk_rp_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
        slot = has_inst ? &cs->pipes_inst[bm] : &cs->pipes[bm];
        rp = win->vk_rp_load;
        samples = VK_SAMPLE_COUNT_1_BIT;
    }
    if (*slot == VK_NULL_HANDLE) {
        *slot = vk_create_pipeline_tang(win, vs, cs->fs_mod, 1, 0, 1, bm, samples, win->vk_pipe_layout_3d, rp, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE, (int)cs->uses_tangent);
    }
    return *slot;
}

static VkPipeline vk_ensure_c3d_skin_shadow_pipe(FLETCH_VK_WIN *win, FletchVkShader3DSlot *cs) {
    if (cs == NULL || cs->vsi_skin_mod == VK_NULL_HANDLE || win->vk_rp_shadow_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    if (cs->pipe_shadow_skin_inst == VK_NULL_HANDLE) {
        cs->pipe_shadow_skin_inst = vk_create_pipeline_ex2(win, cs->vsi_skin_mod, VK_NULL_HANDLE, 1, 0, 0, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_shadow_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE, (int)cs->uses_tangent, 1);
    }
    return cs->pipe_shadow_skin_inst;
}

static VkPipeline vk_get_or_create_c3d_skin_pipe(FLETCH_VK_WIN *win, FletchVkShader3DSlot *cs, uint32_t bm, int is_hdr, int is_msaa) {
    if (cs == NULL || cs->vsi_skin_mod == VK_NULL_HANDLE || cs->fs_mod == VK_NULL_HANDLE || bm >= 4u) return VK_NULL_HANDLE;
    VkPipeline *slot = NULL;
    VkRenderPass rp = VK_NULL_HANDLE;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    if (is_hdr) {
        if (!win->vk_hdr_ok) return VK_NULL_HANDLE;
        if (is_msaa) {
            if (win->vk_msaa_max <= VK_SAMPLE_COUNT_1_BIT || win->vk_rp_hdr_msaa_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
            slot = &cs->pipes_skin_inst_msaa_hdr[bm];
            rp = win->vk_rp_hdr_msaa_load;
            samples = win->vk_msaa_max;
        } else {
            if (win->vk_rp_hdr_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
            slot = &cs->pipes_skin_inst_hdr[bm];
            rp = win->vk_rp_hdr_load;
            samples = VK_SAMPLE_COUNT_1_BIT;
        }
    } else if (is_msaa) {
        if (win->vk_msaa_max <= VK_SAMPLE_COUNT_1_BIT || win->vk_rp_msaa_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
        slot = &cs->pipes_skin_inst_msaa[bm];
        rp = win->vk_rp_msaa_load;
        samples = win->vk_msaa_max;
    } else {
        if (win->vk_rp_load == VK_NULL_HANDLE) return VK_NULL_HANDLE;
        slot = &cs->pipes_skin_inst[bm];
        rp = win->vk_rp_load;
        samples = VK_SAMPLE_COUNT_1_BIT;
    }
    if (*slot == VK_NULL_HANDLE) {
        *slot = vk_create_pipeline_ex2(win, cs->vsi_skin_mod, cs->fs_mod, 1, 0, 1, bm, samples, win->vk_pipe_layout_3d, rp, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE, (int)cs->uses_tangent, 1);
    }
    return *slot;
}

static inline uint64_t vk_hash_mix64(uint64_t h, uint64_t v) {
    h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6u) + (h >> 2u);
    return h;
}

static inline uint64_t vk_hash_dyn_pipe_key(const FletchVkDynPipeKey *k) {
    uint64_t a = 0u, b = 0u;
    memcpy(&a, k, 8u);
    memcpy(&b, (const uint8_t *)k + 8u, 8u);
    return vk_hash_mix64(vk_hash_mix64(0xcbf29ce484222325ULL, a), b);
}

static int vk_dyn_pipes_rehash(FLETCH_VK_WIN *win, size_t new_cap) {
    FletchVkDynPipe *nt = calloc(new_cap, sizeof(FletchVkDynPipe));
    if (nt == NULL) return 0;
    size_t mask = new_cap - 1u;
    for (size_t i = 0u; i < win->vk_dyn_pipes_cap; i++) {
        if (win->vk_dyn_pipes[i].state == 1u) {
            size_t idx = (size_t)win->vk_dyn_pipes[i].hash & mask;
            while (nt[idx].state == 1u) idx = (idx + 1u) & mask;
            nt[idx] = win->vk_dyn_pipes[i];
        }
    }
    free(win->vk_dyn_pipes);
    win->vk_dyn_pipes = nt;
    win->vk_dyn_pipes_cap = new_cap;
    win->vk_dyn_pipes_tomb = 0u;
    return 1;
}

static VkPipeline vk_get_or_create_3d_pipe(
    FLETCH_VK_WIN *win,
    int use_c3d,
    uint32_t sh_slot,
    uint32_t sh_gen,
    uint32_t bm,
    int has_inst,
    int is_hdr,
    int is_msaa,
    uint32_t depth_test,
    uint32_t depth_no_write,
    uint32_t cull_mode,
    int is_skinned
) {
    FletchVkDynPipeKey key;
    memset(&key, 0, sizeof(key));
    key.sh_slot = use_c3d ? sh_slot : 0u;
    key.sh_gen = use_c3d ? sh_gen : 0u;
    key.blend_mode = (uint8_t)(bm <= 6u ? bm : 0u);
    key.has_inst = has_inst ? 1u : 0u;
    key.is_hdr = is_hdr ? 1u : 0u;
    key.is_msaa = is_msaa ? 1u : 0u;
    key.depth_test = (uint8_t)(depth_test <= 2u ? depth_test : 0u);
    key.depth_no_write = depth_no_write ? 1u : 0u;
    key.cull_mode = (uint8_t)(cull_mode <= 2u ? cull_mode : 0u);
    key.is_skinned = is_skinned ? 1u : 0u;
    uint64_t kh = vk_hash_dyn_pipe_key(&key);
    if (win->vk_dyn_pipes_cap > 0u) {
        size_t mask = win->vk_dyn_pipes_cap - 1u;
        size_t idx = (size_t)kh & mask;
        for (size_t p = 0u; p < win->vk_dyn_pipes_cap; p++) {
            FletchVkDynPipe *e = &win->vk_dyn_pipes[idx];
            if (e->state == 0u) break;
            if (e->state == 1u && e->hash == kh && memcmp(&e->key, &key, sizeof(key)) == 0) {
                return e->pipe;
            }
            idx = (idx + 1u) & mask;
        }
    }
    VkShaderModule vs = VK_NULL_HANDLE;
    VkShaderModule fs = VK_NULL_HANDLE;
    int uses_tang = 0;
    int eff_skinned = 0;
    if (use_c3d) {
        if ((size_t)sh_slot >= win->vk_sh3d_len) return VK_NULL_HANDLE;
        FletchVkShader3DSlot *cs = &win->vk_shaders_3d[sh_slot];
        if (!cs->alive || cs->gen != sh_gen) return VK_NULL_HANDLE;
        eff_skinned = (is_skinned && cs->vsi_skin_mod != VK_NULL_HANDLE) ? 1 : 0;
        vs = eff_skinned ? cs->vsi_skin_mod : (has_inst ? cs->vsi_mod : cs->vs_mod);
        fs = cs->fs_mod;
        uses_tang = cs->uses_tangent ? 1 : 0;
    } else {
        if (is_skinned) (void)vk_ensure_skin_vs(win);
        eff_skinned = (is_skinned && win->vk_vs3_skin_inst != VK_NULL_HANDLE) ? 1 : 0;
        vs = eff_skinned ? win->vk_vs3_skin_inst : (has_inst ? win->vk_vs3i : win->vk_vs3);
        fs = (bm == 4u && win->vk_fs3_opaque != VK_NULL_HANDLE) ? win->vk_fs3_opaque : win->vk_fs3;
    }
    if (vs == VK_NULL_HANDLE || fs == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    if (is_hdr && !win->vk_hdr_ok) return VK_NULL_HANDLE;
    if (is_msaa && win->vk_msaa_max <= VK_SAMPLE_COUNT_1_BIT) return VK_NULL_HANDLE;
    VkRenderPass rp = is_hdr
        ? (is_msaa ? win->vk_rp_hdr_msaa_load : win->vk_rp_hdr_load)
        : (is_msaa ? win->vk_rp_msaa_load : win->vk_rp_load);
    if (rp == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    VkSampleCountFlagBits samples = is_msaa ? win->vk_msaa_max : VK_SAMPLE_COUNT_1_BIT;
    VkCompareOp cmp = (key.depth_test == 2u) ? VK_COMPARE_OP_ALWAYS
        : (key.depth_test == 1u) ? VK_COMPARE_OP_LESS_OR_EQUAL : VK_COMPARE_OP_LESS;
    VkBool32 dw = key.depth_no_write ? VK_FALSE : VK_TRUE;
    VkCullModeFlags cm = (key.cull_mode == 1u) ? VK_CULL_MODE_BACK_BIT
        : (key.cull_mode == 2u) ? VK_CULL_MODE_FRONT_BIT : VK_CULL_MODE_NONE;
    VkPipeline pipe = vk_create_pipeline_ex2(win, vs, fs, 1, 0, 1, key.blend_mode, samples, win->vk_pipe_layout_3d, rp, VK_TRUE, dw, cmp, cm, uses_tang, eff_skinned);
    if (pipe == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    if (win->vk_dyn_pipes_cap == 0u || (win->vk_dyn_pipes_len + win->vk_dyn_pipes_tomb + 1u) * 10u >= win->vk_dyn_pipes_cap * 7u) {
        size_t nc = win->vk_dyn_pipes_cap == 0u ? 64u : ((win->vk_dyn_pipes_len * 2u >= win->vk_dyn_pipes_cap) ? (win->vk_dyn_pipes_cap * 2u) : win->vk_dyn_pipes_cap);
        if (!vk_dyn_pipes_rehash(win, nc)) {
            vkDestroyPipeline(win->vk_dev, pipe, NULL);
            return VK_NULL_HANDLE;
        }
    }
    {
        size_t mask = win->vk_dyn_pipes_cap - 1u;
        size_t idx = (size_t)kh & mask;
        while (win->vk_dyn_pipes[idx].state == 1u) idx = (idx + 1u) & mask;
        if (win->vk_dyn_pipes[idx].state == 2u && win->vk_dyn_pipes_tomb > 0u) win->vk_dyn_pipes_tomb--;
        win->vk_dyn_pipes[idx].hash = kh;
        win->vk_dyn_pipes[idx].state = 1u;
        win->vk_dyn_pipes[idx].key = key;
        win->vk_dyn_pipes[idx].pipe = pipe;
        win->vk_dyn_pipes_len++;
    }
    return pipe;
}



static VkFramebuffer vk_create_fb(FLETCH_VK_WIN *win, VkImageView col, VkImageView dep, uint32_t w, uint32_t h) {
    VkImageView views[2] = { col, dep };
    VkFramebufferCreateInfo fbci = {
        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = win->vk_rp_load,
        .attachmentCount = 2u,
        .pAttachments = views,
        .width = w,
        .height = h,
        .layers = 1u,
    };
    VkFramebuffer fb = VK_NULL_HANDLE;
    (void)vkCreateFramebuffer(win->vk_dev, &fbci, NULL, &fb);
    return fb;
}

static void vk_active_target(
    FLETCH_VK_WIN *win,
    VkImage *out_img,
    VkImageLayout **out_layout,
    VkFramebuffer *out_fb,
    uint32_t *out_w,
    uint32_t *out_h,
    int32_t **out_pending_clear,
    uint8_t **out_clear_rgba
) {
    if (win->vk_rt_depth > 0) {
        int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
        FletchVkRtSlot *rt = &win->vk_rt[rt_i];
        FletchVkTexSlot *tx = &win->vk_tex[rt->tex_slot];
        if (rt->msaa_samples > 1u && rt->msaa_color_img != VK_NULL_HANDLE) {
            *out_img = rt->msaa_color_img;
            *out_layout = &rt->msaa_color_layout;
        } else {
            *out_img = tx->image;
            *out_layout = &tx->layout;
        }
        *out_fb = rt->fb;
        *out_w = rt->width;
        *out_h = rt->height;
        *out_pending_clear = &rt->pending_clear;
        *out_clear_rgba = rt->clear_rgba;
    } else {
        *out_img = win->vk_color_img;
        *out_layout = &win->vk_color_layout;
        *out_fb = win->vk_fb;
        *out_w = win->vk_color_w > 0u ? win->vk_color_w : win->width;
        *out_h = win->vk_color_h > 0u ? win->vk_color_h : win->height;
        *out_pending_clear = &win->pending_clear;
        *out_clear_rgba = win->clear_rgba;
    }
}

static int vk_active_is_hdr(const FLETCH_VK_WIN *win) {
    if (win->vk_rt_depth > 0) {
        int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
        if (rt_i >= 0 && (size_t)rt_i < win->vk_rt_len && win->vk_rt[rt_i].alive) {
            return win->vk_rt[rt_i].hdr != 0u;
        }
    }
    return 0;
}

static VkRenderPass vk_active_rp(const FLETCH_VK_WIN *win, int do_clear, int is_msaa, int is_hdr) {
    if (is_hdr) {
        if (is_msaa) return do_clear ? win->vk_rp_hdr_msaa_clear : win->vk_rp_hdr_msaa_load;
        return do_clear ? win->vk_rp_hdr_clear : win->vk_rp_hdr_load;
    }
    if (is_msaa) return do_clear ? win->vk_rp_msaa_clear : win->vk_rp_msaa_load;
    return do_clear ? win->vk_rp_clear : win->vk_rp_load;
}

static VkImageAspectFlags vk_depth_barrier_aspect(const FLETCH_VK_WIN *win) {
    return (win->vk_depth_fmt == VK_FORMAT_D32_SFLOAT)
        ? VK_IMAGE_ASPECT_DEPTH_BIT
        : (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);
}

static void vk_prepare_active_rt_depth(FLETCH_VK_WIN *win, VkCommandBuffer cb, int do_clear) {
    if (do_clear || win->vk_rt_depth <= 0) return;
    int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
    if (rt_i < 0 || (size_t)rt_i >= win->vk_rt_len) return;
    FletchVkRtSlot *rt = &win->vk_rt[rt_i];
    VkImageAspectFlags d_aspect = vk_depth_barrier_aspect(win);
    if (rt->msaa_samples > 1u) {
        if (rt->msaa_depth_img != VK_NULL_HANDLE && rt->msaa_depth_layout != VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
            vk_transition_image_ex(cb, rt->msaa_depth_img, d_aspect, 0u, 1u,
                rt->msaa_depth_layout, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
            rt->msaa_depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            win->vk_frame_has_cmds = 1;
        }
    } else if (rt->depth_img != VK_NULL_HANDLE && rt->depth_layout != VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
        vk_transition_image_ex(cb, rt->depth_img, d_aspect, 0u, 1u,
            rt->depth_layout, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        rt->depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        if (rt->depth_tex_gen != 0u && rt->depth_tex_slot < win->vk_tex_len) {
            win->vk_tex[rt->depth_tex_slot].layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        }
        win->vk_frame_has_cmds = 1;
    }
}

static void vk_mark_active_rt_depth_attached(FLETCH_VK_WIN *win) {
    if (win->vk_rt_depth <= 0) return;
    int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
    if (rt_i < 0 || (size_t)rt_i >= win->vk_rt_len) return;
    FletchVkRtSlot *rt = &win->vk_rt[rt_i];
    if (rt->msaa_samples > 1u) {
        rt->msaa_depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    } else {
        rt->depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        if (rt->depth_tex_gen != 0u && rt->depth_tex_slot < win->vk_tex_len) {
            win->vk_tex[rt->depth_tex_slot].layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        }
    }
}

static void vk_sync_rt_depth_tex_layout(FLETCH_VK_WIN *win, uint32_t tex_slot, uint32_t tex_gen, VkImageLayout new_layout) {
    if (tex_gen == 0u || tex_slot >= win->vk_tex_len) return;
    for (size_t i = 0u; i < win->vk_rt_len; i++) {
        FletchVkRtSlot *rt = &win->vk_rt[i];
        if (rt->alive && rt->msaa_samples <= 1u && rt->depth_tex_gen != 0u &&
            rt->depth_tex_slot == tex_slot && rt->depth_tex_gen == tex_gen) {
            rt->depth_layout = new_layout;
        }
    }
}

static int vk_is_active_rt_tex(const FLETCH_VK_WIN *win, uint32_t tex_slot, uint32_t tex_gen) {
    if (win->vk_rt_depth <= 0 || tex_gen == 0u || tex_slot >= win->vk_tex_len) return 0;
    int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
    if (rt_i < 0 || (size_t)rt_i >= win->vk_rt_len) return 0;
    const FletchVkRtSlot *rt = &win->vk_rt[rt_i];
    if (!rt->alive) return 0;
    if (rt->tex_slot == tex_slot && win->vk_tex[tex_slot].gen == tex_gen) return 1;
    if (rt->depth_tex_gen != 0u && rt->depth_tex_slot == tex_slot && win->vk_tex[tex_slot].gen == tex_gen) return 1;
    return 0;
}

static void vk_reclaim_tex_slot(FLETCH_VK_WIN *win, uint32_t slot) {
    if (slot >= win->vk_tex_len) return;
    win->vk_tex[slot].alive = 0u;
    win->vk_tex[slot].rt_owned = 0u;
    win->vk_tex[slot].is_depth = 0u;
    win->vk_tex[slot].is_compressed = 0u;
    win->vk_tex[slot].mip_levels = 0u;
    if (win->vk_tex_free_len == win->vk_tex_free_cap) {
        size_t nc = win->vk_tex_free_cap == 0u ? 16u : win->vk_tex_free_cap * 2u;
        uint32_t *nf = realloc(win->vk_tex_free, nc * sizeof(uint32_t));
        if (nf != NULL) { win->vk_tex_free = nf; win->vk_tex_free_cap = nc; }
    }
    if (win->vk_tex_free_len < win->vk_tex_free_cap) win->vk_tex_free[win->vk_tex_free_len++] = slot;
}

static void vk_reclaim_rt_slot(FLETCH_VK_WIN *win, uint32_t slot) {
    if (slot >= win->vk_rt_len) return;
    win->vk_rt[slot].alive = 0u;
    if (win->vk_rt_free_len == win->vk_rt_free_cap) {
        size_t nc = win->vk_rt_free_cap == 0u ? 8u : win->vk_rt_free_cap * 2u;
        uint32_t *nf = realloc(win->vk_rt_free, nc * sizeof(uint32_t));
        if (nf != NULL) { win->vk_rt_free = nf; win->vk_rt_free_cap = nc; }
    }
    if (slot < win->vk_rt_len && win->vk_rt[slot].msaa_depth_dirty) {
        win->vk_rt[slot].msaa_depth_dirty = 0u;
        if (win->vk_msaa_dirty_rt_count > 0u) win->vk_msaa_dirty_rt_count--;
    }
    if (win->vk_rt_free_len < win->vk_rt_free_cap) win->vk_rt_free[win->vk_rt_free_len++] = slot;
}



static int vk_begin_color_rp(
    FLETCH_VK_WIN *win,
    VkCommandBuffer cb,
    VkImage img,
    VkImageLayout *layout,
    VkFramebuffer fb,
    uint32_t aw,
    uint32_t ah,
    int32_t *pend_clear,
    const uint8_t *clr,
    int is_msaa,
    int is_hdr
) {
    int do_clear = (*pend_clear || *layout == VK_IMAGE_LAYOUT_UNDEFINED);
    if (!do_clear && win->vk_rp_active_fb == fb && !win->vk_rp_active_shadow &&
        win->vk_rp_active_w == aw && win->vk_rp_active_h == ah &&
        *layout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
        return 1;
    }
    vk_end_active_rp(win);
    if (!do_clear && *layout != VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
        vk_transition_image(cb, img, *layout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    }
    vk_prepare_active_rt_depth(win, cb, do_clear);
    VkClearValue clears[2];
    clears[0].color.float32[0] = (float)clr[0] / 255.0f;
    clears[0].color.float32[1] = (float)clr[1] / 255.0f;
    clears[0].color.float32[2] = (float)clr[2] / 255.0f;
    clears[0].color.float32[3] = (float)clr[3] / 255.0f;
    clears[1].depthStencil.depth = 1.0f;
    clears[1].depthStencil.stencil = 0u;
    VkRenderPass rp = vk_active_rp(win, do_clear, is_msaa, is_hdr);
    VkRenderPassBeginInfo rpbi = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = rp,
        .framebuffer = fb,
        .renderArea = { .offset = { 0, 0 }, .extent = { aw, ah } },
        .clearValueCount = do_clear ? 2u : 0u,
        .pClearValues = do_clear ? clears : NULL,
    };
    vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
    win->vk_rp_active_fb = fb;
    win->vk_rp_active_rp = rp;
    win->vk_rp_active_shadow = 0;
    win->vk_rp_active_w = aw;
    win->vk_rp_active_h = ah;
    vk_reset_rp_shadow(win);
    *layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    *pend_clear = 0;
    vk_mark_active_rt_depth_attached(win);
    win->vk_frame_has_cmds = 1;
    return 1;
}

static void vk_resolve_rt_depth_now(FLETCH_VK_WIN *win, FletchVkRtSlot *rt) {
    if (rt == NULL || !rt->alive || rt->msaa_samples <= 1u || !rt->msaa_depth_dirty) return;
    if (rt->depth_res_fb == VK_NULL_HANDLE || rt->depth_res_desc == VK_NULL_HANDLE ||
        win->vk_depth_res_pipe == VK_NULL_HANDLE || rt->msaa_depth_img == VK_NULL_HANDLE) {
        rt->msaa_depth_dirty = 0u;
        if (win->vk_msaa_dirty_rt_count > 0u) win->vk_msaa_dirty_rt_count--;
        return;
    }
    vk_end_active_rp(win);
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) return;
    VkImageAspectFlags d_aspect = vk_depth_barrier_aspect(win);
    vk_transition_image_ex(cb, rt->msaa_depth_img, d_aspect, 0u, 1u,
        rt->msaa_depth_layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    VkClearValue dcv;
    dcv.depthStencil.depth = 1.0f;
    dcv.depthStencil.stencil = 0u;
    VkRenderPassBeginInfo drpbi = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = win->vk_rp_depth_res,
        .framebuffer = rt->depth_res_fb,
        .renderArea = { .offset = { 0, 0 }, .extent = { rt->width, rt->height } },
        .clearValueCount = 1u,
        .pClearValues = &dcv,
    };
    vkCmdBeginRenderPass(cb, &drpbi, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, win->vk_depth_res_pipe);
    VkViewport vp = { .x = 0.0f, .y = 0.0f, .width = (float)rt->width, .height = (float)rt->height, .minDepth = 0.0f, .maxDepth = 1.0f };
    VkRect2D sc = { .offset = { 0, 0 }, .extent = { rt->width, rt->height } };
    vkCmdSetViewport(cb, 0u, 1u, &vp);
    vkCmdSetScissor(cb, 0u, 1u, &sc);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, win->vk_depth_res_layout, 0u, 1u, &rt->depth_res_desc, 0u, NULL);
    vkCmdDraw(cb, 3u, 1u, 0u, 0u);
    vkCmdEndRenderPass(cb);
    vk_transition_image_ex(cb, rt->msaa_depth_img, d_aspect, 0u, 1u,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    vk_transition_image_ex(cb, rt->depth_img, d_aspect, 0u, 1u,
        VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    rt->msaa_depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    rt->depth_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    if (rt->depth_tex_gen != 0u && rt->depth_tex_slot < win->vk_tex_len) {
        win->vk_tex[rt->depth_tex_slot].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    rt->msaa_depth_dirty = 0u;
    if (win->vk_msaa_dirty_rt_count > 0u) win->vk_msaa_dirty_rt_count--;
    win->vk_frame_has_cmds = 1;
}

static void vk_ensure_rt_depth_resolved(FLETCH_VK_WIN *win, uint32_t tex_slot, uint32_t tex_gen) {
    if (win->vk_msaa_dirty_rt_count == 0u || tex_gen == 0u || tex_slot >= win->vk_tex_len) return;
    for (size_t i = 0u; i < win->vk_rt_len; i++) {
        FletchVkRtSlot *rt = &win->vk_rt[i];
        if (rt->alive && rt->msaa_samples > 1u && rt->msaa_depth_dirty &&
            rt->depth_tex_gen == tex_gen && rt->depth_tex_slot == tex_slot) {
            vk_resolve_rt_depth_now(win, rt);
            return;
        }
    }
}

static int vk_flush_main_clear(FLETCH_VK_WIN *win) {
    if (win->vk_lost) return 0;
    if (!win->vk_ready || !win->pending_clear || win->vk_fb == VK_NULL_HANDLE) return 1;
    vk_end_active_rp(win);
    uint32_t aw = win->vk_color_w > 0u ? win->vk_color_w : win->width;
    uint32_t ah = win->vk_color_h > 0u ? win->vk_color_h : win->height;
    if (aw == 0u || ah == 0u) return 0;
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) return 0;
    VkClearValue clears[2];
    clears[0].color.float32[0] = (float)win->clear_rgba[0] / 255.0f;
    clears[0].color.float32[1] = (float)win->clear_rgba[1] / 255.0f;
    clears[0].color.float32[2] = (float)win->clear_rgba[2] / 255.0f;
    clears[0].color.float32[3] = (float)win->clear_rgba[3] / 255.0f;
    clears[1].depthStencil.depth = 1.0f;
    clears[1].depthStencil.stencil = 0u;
    VkRenderPassBeginInfo rpbi = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = win->vk_rp_clear,
        .framebuffer = win->vk_fb,
        .renderArea = { .offset = { 0, 0 }, .extent = { aw, ah } },
        .clearValueCount = 2u,
        .pClearValues = clears,
    };
    vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdEndRenderPass(cb);
    win->vk_color_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    win->pending_clear = 0;
    win->vk_frame_has_cmds = 1;
    return 1;
}

static int vk_resize_main_target(FLETCH_VK_WIN *win, uint32_t w, uint32_t h) {
    if (!win->vk_ready || win->vk_lost || w == 0u || h == 0u) return 0;
    if (win->vk_color_w == w && win->vk_color_h == h && win->vk_fb != VK_NULL_HANDLE) return 1;
    if (!vk_flush_2d_internal(win)) return 0;
    vk_end_active_rp(win);
    VkImage nc_img = VK_NULL_HANDLE, nd_img = VK_NULL_HANDLE;
    VkDeviceMemory nc_mem = VK_NULL_HANDLE, nd_mem = VK_NULL_HANDLE;
    VkImageView nc_view = VK_NULL_HANDLE, nd_view = VK_NULL_HANDLE;
    VkFramebuffer nfb = VK_NULL_HANDLE;
    if (!vk_create_image(win, w, h, VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &nc_img, &nc_mem, &nc_view)) return 0;
    if (!vk_create_image(win, w, h, win->vk_depth_fmt,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            vk_depth_barrier_aspect(win), &nd_img, &nd_mem, &nd_view)) {
        vkDestroyImageView(win->vk_dev, nc_view, NULL);
        vkDestroyImage(win->vk_dev, nc_img, NULL);
        vkFreeMemory(win->vk_dev, nc_mem, NULL);
        return 0;
    }
    nfb = vk_create_fb(win, nc_view, nd_view, w, h);
    if (nfb == VK_NULL_HANDLE) {
        vkDestroyImageView(win->vk_dev, nd_view, NULL);
        vkDestroyImage(win->vk_dev, nd_img, NULL);
        vkFreeMemory(win->vk_dev, nd_mem, NULL);
        vkDestroyImageView(win->vk_dev, nc_view, NULL);
        vkDestroyImage(win->vk_dev, nc_img, NULL);
        vkFreeMemory(win->vk_dev, nc_mem, NULL);
        return 0;
    }
    vk_retire_fb_safe(win, win->vk_fb);
    vk_retire_img_safe(win, win->vk_depth_img, win->vk_depth_view, vk_alloc_dedicated(win->vk_depth_mem));
    vk_retire_img_safe(win, win->vk_color_img, win->vk_color_view, vk_alloc_dedicated(win->vk_color_mem));
    win->vk_color_img = nc_img; win->vk_color_mem = nc_mem; win->vk_color_view = nc_view;
    win->vk_depth_img = nd_img; win->vk_depth_mem = nd_mem; win->vk_depth_view = nd_view;
    win->vk_fb = nfb;
    win->vk_color_w = w; win->vk_color_h = h;
    win->vk_color_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    win->pending_clear = 1;
    return 1;
}

static void vk_destroy_swapchain(FLETCH_VK_WIN *win) {
    if (win->vk_dev == VK_NULL_HANDLE) return;
    if (win->vk_sc_sem_done != NULL) {
        for (uint32_t i = 0u; i < win->vk_sc_count; i++) {
            if (win->vk_sc_sem_done[i] != VK_NULL_HANDLE) {
                vkDestroySemaphore(win->vk_dev, win->vk_sc_sem_done[i], NULL);
            }
        }
        free(win->vk_sc_sem_done);
        win->vk_sc_sem_done = NULL;
    }
    free(win->vk_sc_img_frame);
    win->vk_sc_img_frame = NULL;
    free(win->vk_sc_img_seq);
    win->vk_sc_img_seq = NULL;
    free(win->vk_sc_images);
    win->vk_sc_images = NULL;
    win->vk_sc_count = 0u;
    if (win->vk_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(win->vk_dev, win->vk_swapchain, NULL);
        win->vk_swapchain = VK_NULL_HANDLE;
    }
}

static int vk_recreate_sc_semaphores(FLETCH_VK_WIN *win) {
    if (win->vk_dev == VK_NULL_HANDLE || win->vk_lost) return 0;
    (void)vk_drain_gpu(win);
    if (win->vk_lost) return 0;
    VkSemaphoreCreateInfo smci = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
    for (uint32_t i = 0u; i < FLETCH_VK_FRAMES_IN_FLIGHT; i++) {
        if (win->vk_frames[i].sem_acq != VK_NULL_HANDLE) {
            vkDestroySemaphore(win->vk_dev, win->vk_frames[i].sem_acq, NULL);
            win->vk_frames[i].sem_acq = VK_NULL_HANDLE;
        }
        VkResult sr = vkCreateSemaphore(win->vk_dev, &smci, NULL, &win->vk_frames[i].sem_acq);
        if (sr != VK_SUCCESS) {
            if (sr == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
            win->vk_frames[i].sem_acq = VK_NULL_HANDLE;
            return 0;
        }
    }
    if (win->vk_sc_sem_done != NULL && win->vk_sc_count > 0u) {
        for (uint32_t i = 0u; i < win->vk_sc_count; i++) {
            if (win->vk_sc_sem_done[i] != VK_NULL_HANDLE) {
                vkDestroySemaphore(win->vk_dev, win->vk_sc_sem_done[i], NULL);
                win->vk_sc_sem_done[i] = VK_NULL_HANDLE;
            }
            VkResult sr = vkCreateSemaphore(win->vk_dev, &smci, NULL, &win->vk_sc_sem_done[i]);
            if (sr != VK_SUCCESS) {
                if (sr == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
                win->vk_sc_sem_done[i] = VK_NULL_HANDLE;
                return 0;
            }
        }
    }
    return 1;
}

static int vk_create_swapchain(FLETCH_VK_WIN *win) {
    if (win->vk_surface == VK_NULL_HANDLE || win->vk_dev == VK_NULL_HANDLE) return -1;
    win->vk_sc_dirty = 1;
    VkSurfaceCapabilitiesKHR caps;
    VkResult sc_cap = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(win->vk_phys, win->vk_surface, &caps);
    if (sc_cap != VK_SUCCESS) {
        if (sc_cap == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    uint32_t fmt_count = 0u;
    VkResult sc_fc = vkGetPhysicalDeviceSurfaceFormatsKHR(win->vk_phys, win->vk_surface, &fmt_count, NULL);
    if (sc_fc != VK_SUCCESS || fmt_count == 0u) {
        if (sc_fc == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    VkSurfaceFormatKHR *fmts = calloc(fmt_count, sizeof(VkSurfaceFormatKHR));
    if (fmts == NULL) return -1;
    VkResult sc_fl = vkGetPhysicalDeviceSurfaceFormatsKHR(win->vk_phys, win->vk_surface, &fmt_count, fmts);
    if (sc_fl != VK_SUCCESS || fmt_count == 0u) {
        free(fmts);
        if (sc_fl == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    VkSurfaceFormatKHR chosen = { .format = VK_FORMAT_UNDEFINED, .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR };
    for (uint32_t i = 0u; i < fmt_count; i++) {
        if (fmts[i].format == VK_FORMAT_B8G8R8A8_UNORM || fmts[i].format == VK_FORMAT_R8G8B8A8_UNORM) {
            VkFormatProperties fp;
            memset(&fp, 0, sizeof(fp));
            vkGetPhysicalDeviceFormatProperties(win->vk_phys, fmts[i].format, &fp);
            if ((fp.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT) != 0u) {
                chosen = fmts[i];
                break;
            }
        }
    }
    if (chosen.format == VK_FORMAT_UNDEFINED) {
        for (uint32_t i = 0u; i < fmt_count; i++) {
            VkFormatProperties fp;
            memset(&fp, 0, sizeof(fp));
            vkGetPhysicalDeviceFormatProperties(win->vk_phys, fmts[i].format, &fp);
            if ((fp.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT) != 0u) {
                chosen = fmts[i];
                break;
            }
        }
    }
    free(fmts);
    if (chosen.format == VK_FORMAT_UNDEFINED) return -1;
    VkExtent2D ext = caps.currentExtent;
    uint32_t wl_s = FLETCH_VK_WL_SCALE(win);
    if (ext.width == 0xFFFFFFFFu || ext.height == 0xFFFFFFFFu) {
        ext.width = win->width * wl_s;
        ext.height = win->height * wl_s;
        if (ext.width < caps.minImageExtent.width) ext.width = caps.minImageExtent.width;
        if (ext.width > caps.maxImageExtent.width) ext.width = caps.maxImageExtent.width;
        if (ext.height < caps.minImageExtent.height) ext.height = caps.minImageExtent.height;
        if (ext.height > caps.maxImageExtent.height) ext.height = caps.maxImageExtent.height;
        if (wl_s > 1u) {
            ext.width = (ext.width / wl_s) * wl_s;
            ext.height = (ext.height / wl_s) * wl_s;
        }
    }
    if (ext.width == 0u || ext.height == 0u) return 0;
    uint32_t img_count = caps.minImageCount + 1u;
    if (caps.maxImageCount > 0u && img_count > caps.maxImageCount) img_count = caps.maxImageCount;
    VkImageUsageFlags usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if ((caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0u) return -1;
    static const VkCompositeAlphaFlagBitsKHR kAlphaPref[4] = {
        VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
        VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
        VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
    };
    VkCompositeAlphaFlagBitsKHR comp_alpha = (VkCompositeAlphaFlagBitsKHR)0;
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        if ((caps.supportedCompositeAlpha & kAlphaPref[ai]) != 0u) {
            comp_alpha = kAlphaPref[ai];
            break;
        }
    }
    if (comp_alpha == (VkCompositeAlphaFlagBitsKHR)0) return -1;
    VkSwapchainKHR old_sc = win->vk_swapchain;
    VkSwapchainCreateInfoKHR sci = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = win->vk_surface,
        .minImageCount = img_count,
        .imageFormat = chosen.format,
        .imageColorSpace = chosen.colorSpace,
        .imageExtent = ext,
        .imageArrayLayers = 1u,
        .imageUsage = usage,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = caps.currentTransform,
        .compositeAlpha = comp_alpha,
        .presentMode = VK_PRESENT_MODE_FIFO_KHR,
        .clipped = VK_TRUE,
        .oldSwapchain = old_sc,
    };
    VkSwapchainKHR new_sc = VK_NULL_HANDLE;
    VkResult sc_cr = vkCreateSwapchainKHR(win->vk_dev, &sci, NULL, &new_sc);
    vk_destroy_swapchain(win);
    if (sc_cr != VK_SUCCESS) {
        if (new_sc != VK_NULL_HANDLE) vkDestroySwapchainKHR(win->vk_dev, new_sc, NULL);
        if (sc_cr == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    win->vk_swapchain = new_sc;
    win->vk_sc_fmt = chosen.format;
    win->vk_sc_extent = ext;
    uint32_t sc_n = 0u;
    VkResult sc_ic = vkGetSwapchainImagesKHR(win->vk_dev, win->vk_swapchain, &sc_n, NULL);
    if (sc_ic != VK_SUCCESS || sc_n == 0u) {
        vk_destroy_swapchain(win);
        if (sc_ic == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    win->vk_sc_images = calloc(sc_n, sizeof(VkImage));
    win->vk_sc_sem_done = calloc(sc_n, sizeof(VkSemaphore));
    win->vk_sc_img_frame = calloc(sc_n, sizeof(uint32_t));
    win->vk_sc_img_seq = calloc(sc_n, sizeof(uint64_t));
    if (win->vk_sc_images == NULL || win->vk_sc_sem_done == NULL || win->vk_sc_img_frame == NULL || win->vk_sc_img_seq == NULL) {
        vk_destroy_swapchain(win);
        return -1;
    }
    VkResult sc_il = vkGetSwapchainImagesKHR(win->vk_dev, win->vk_swapchain, &sc_n, win->vk_sc_images);
    if (sc_il != VK_SUCCESS || sc_n == 0u) {
        vk_destroy_swapchain(win);
        if (sc_il == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    win->vk_sc_count = sc_n;
    VkSemaphoreCreateInfo smci = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
    for (uint32_t i = 0u; i < sc_n; i++) {
        VkResult sr = vkCreateSemaphore(win->vk_dev, &smci, NULL, &win->vk_sc_sem_done[i]);
        if (sr != VK_SUCCESS) {
            if (sr == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
            vk_destroy_swapchain(win);
            return -1;
        }
    }
    win->vk_sc_dirty = 0;
    return 1;
}

static const char *const kFletchVkVsFsq =
    "#version 450\n"
    "void main() {\n"
    "    vec2 p = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));\n"
    "    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

static const char *const kFletchVkShQuadVs =
    "#version 450\n"
    "layout(location=0) in vec4 a_qpos;\n"
    "layout(location=1) in vec4 a_quv;\n"
    "layout(location=2) in vec4 a_qcol;\n"
    "layout(location=3) in vec4 a_qaux;\n"
    "layout(set=0, binding=0, std140) uniform UFrame { vec2 resolution; float time; float dpr; vec2 pointer; float seed; float pad0; } _f_ubo;\n"
    "layout(location=1) out vec2 _q_uv;\n"
    "layout(location=2) out vec2 _q_size;\n"
    "layout(location=3) out vec2 _q_atlas_uv;\n"
    "layout(location=4) out vec4 _q_tint;\n"
    "layout(location=5) out vec4 _q_aux;\n"
    "void main() {\n"
    "    vec2 corners[6] = vec2[6](vec2(0.0, 0.0), vec2(0.0, 1.0), vec2(1.0, 1.0), vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(1.0, 0.0));\n"
    "    vec2 p = corners[gl_VertexIndex % 6];\n"
    "    vec2 vp = max(_f_ubo.resolution, vec2(1.0));\n"
    "    vec2 px = a_qpos.xy + p * a_qpos.zw;\n"
    "    vec2 ndc = vec2((px.x / vp.x) * 2.0 - 1.0, (px.y / vp.y) * 2.0 - 1.0);\n"
    "    gl_Position = vec4(ndc, 0.0, 1.0);\n"
    "    _q_uv = p;\n"
    "    _q_size = a_qpos.zw;\n"
    "    _q_atlas_uv = a_quv.xy + p * a_quv.zw;\n"
    "    _q_tint = a_qcol;\n"
    "    _q_aux = a_qaux;\n"
    "}\n";

static const char *const kFletchVkFsDepthResolve =
    "#version 450\n"
    "layout(set=0, binding=0) uniform sampler2DMS u_msaa_depth;\n"
    "void main() {\n"
    "    gl_FragDepth = texelFetch(u_msaa_depth, ivec2(gl_FragCoord.xy), 0).r;\n"
    "}\n";

static VkPipeline vk_create_depth_resolve_pipe(FLETCH_VK_WIN *win, VkShaderModule fs) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = win->vk_sh_vs, .pName = "main" },
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main" },
    };
    VkPipelineVertexInputStateCreateInfo vi = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    VkPipelineInputAssemblyStateCreateInfo ia = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    VkPipelineViewportStateCreateInfo vp = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1u,
        .scissorCount = 1u,
    };
    VkPipelineRasterizationStateCreateInfo rs = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    VkPipelineMultisampleStateCreateInfo ms = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };
    VkPipelineDepthStencilStateCreateInfo ds = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = VK_TRUE,
        .depthWriteEnable = VK_TRUE,
        .depthCompareOp = VK_COMPARE_OP_ALWAYS,
    };
    VkPipelineColorBlendStateCreateInfo cb = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = 0u,
    };
    VkDynamicState dyns[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dy = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 2u,
        .pDynamicStates = dyns,
    };
    VkGraphicsPipelineCreateInfo pci = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2u,
        .pStages = stages,
        .pVertexInputState = &vi,
        .pInputAssemblyState = &ia,
        .pViewportState = &vp,
        .pRasterizationState = &rs,
        .pMultisampleState = &ms,
        .pDepthStencilState = &ds,
        .pColorBlendState = &cb,
        .pDynamicState = &dy,
        .layout = win->vk_depth_res_layout,
        .renderPass = win->vk_rp_depth_res,
        .subpass = 0u,
    };
    VkPipeline pipe = VK_NULL_HANDLE;
    (void)vkCreateGraphicsPipelines(win->vk_dev, win->vk_pipe_cache, 1u, &pci, NULL, &pipe);
    return pipe;
}

static VkPipeline vk_create_shader_pipe_rp_st(FLETCH_VK_WIN *win, VkShaderModule fs, uint32_t blend_mode, VkSampleCountFlagBits samples, VkRenderPass rp, int is_quad, uint32_t stencil_mode) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = is_quad ? win->vk_sh_quad_vs : win->vk_sh_vs, .pName = "main" },
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main" },
    };
    VkVertexInputBindingDescription qbind = { .binding = 0u, .stride = 64u, .inputRate = VK_VERTEX_INPUT_RATE_INSTANCE };
    VkVertexInputAttributeDescription qattrs[4] = {
        { .location = 0u, .binding = 0u, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = 0u },
        { .location = 1u, .binding = 0u, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = 16u },
        { .location = 2u, .binding = 0u, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = 32u },
        { .location = 3u, .binding = 0u, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = 48u },
    };
    VkPipelineVertexInputStateCreateInfo vi = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = is_quad ? 1u : 0u,
        .pVertexBindingDescriptions = is_quad ? &qbind : NULL,
        .vertexAttributeDescriptionCount = is_quad ? 4u : 0u,
        .pVertexAttributeDescriptions = is_quad ? qattrs : NULL,
    };
    VkPipelineInputAssemblyStateCreateInfo ia = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    VkPipelineViewportStateCreateInfo vp = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1u,
        .scissorCount = 1u,
    };
    VkPipelineRasterizationStateCreateInfo rs = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    VkPipelineMultisampleStateCreateInfo ms = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = samples,
    };
    VkPipelineDepthStencilStateCreateInfo ds = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = VK_FALSE,
        .depthWriteEnable = VK_FALSE,
    };
    vk_fill_stencil_state(&ds, stencil_mode);
    VkPipelineColorBlendAttachmentState ba = vk_blend_state(blend_mode);
    VkPipelineColorBlendStateCreateInfo cb = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = 1u,
        .pAttachments = &ba,
    };
    VkDynamicState dyns[3] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_STENCIL_REFERENCE };
    VkPipelineDynamicStateCreateInfo dy = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 3u,
        .pDynamicStates = dyns,
    };
    VkGraphicsPipelineCreateInfo pci = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2u,
        .pStages = stages,
        .pVertexInputState = &vi,
        .pInputAssemblyState = &ia,
        .pViewportState = &vp,
        .pRasterizationState = &rs,
        .pMultisampleState = &ms,
        .pDepthStencilState = &ds,
        .pColorBlendState = &cb,
        .pDynamicState = &dy,
        .layout = win->vk_sh_layout,
        .renderPass = rp,
        .subpass = 0u,
    };
    VkPipeline pipe = VK_NULL_HANDLE;
    (void)vkCreateGraphicsPipelines(win->vk_dev, win->vk_pipe_cache, 1u, &pci, NULL, &pipe);
    return pipe;
}

static VkPipeline vk_create_shader_pipe_rp_ex(FLETCH_VK_WIN *win, VkShaderModule fs, uint32_t blend_mode, VkSampleCountFlagBits samples, VkRenderPass rp, int is_quad) {
    return vk_create_shader_pipe_rp_st(win, fs, blend_mode, samples, rp, is_quad, 0u);
}

static VkPipeline vk_create_builtin_2d_st_pipe(FLETCH_VK_WIN *win, uint32_t blend_mode, uint32_t stencil_mode, VkSampleCountFlagBits samples, VkRenderPass rp) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = win->vk_vs2, .pName = "main" },
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = win->vk_fs2, .pName = "main" },
    };
    VkVertexInputBindingDescription bind = { .binding = 0u, .stride = (uint32_t)sizeof(FLETCH_VK_TYPE(Vertex2D)), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription attrs[3] = {
        { .location = 0u, .binding = 0u, .format = VK_FORMAT_R32G32_SFLOAT, .offset = 0u },
        { .location = 1u, .binding = 0u, .format = VK_FORMAT_R32G32_SFLOAT, .offset = 8u },
        { .location = 2u, .binding = 0u, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = 16u },
    };
    VkPipelineVertexInputStateCreateInfo vi = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 1u,
        .pVertexBindingDescriptions = &bind,
        .vertexAttributeDescriptionCount = 3u,
        .pVertexAttributeDescriptions = attrs,
    };
    VkPipelineInputAssemblyStateCreateInfo ia = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
    VkPipelineViewportStateCreateInfo vp = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1u, .scissorCount = 1u };
    VkPipelineRasterizationStateCreateInfo rs = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1.0f };
    VkPipelineMultisampleStateCreateInfo ms = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = samples };
    VkPipelineDepthStencilStateCreateInfo ds = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .depthTestEnable = VK_FALSE, .depthWriteEnable = VK_FALSE };
    vk_fill_stencil_state(&ds, stencil_mode);
    VkPipelineColorBlendAttachmentState ba = vk_blend_state(blend_mode);
    VkPipelineColorBlendStateCreateInfo cb = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1u, .pAttachments = &ba };
    VkDynamicState dyns[3] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_STENCIL_REFERENCE };
    VkPipelineDynamicStateCreateInfo dy = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 3u, .pDynamicStates = dyns };
    VkGraphicsPipelineCreateInfo pci = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2u, .pStages = stages, .pVertexInputState = &vi, .pInputAssemblyState = &ia,
        .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms, .pDepthStencilState = &ds,
        .pColorBlendState = &cb, .pDynamicState = &dy, .layout = win->vk_pipe_layout, .renderPass = rp, .subpass = 0u,
    };
    VkPipeline pipe = VK_NULL_HANDLE;
    (void)vkCreateGraphicsPipelines(win->vk_dev, win->vk_pipe_cache, 1u, &pci, NULL, &pipe);
    return pipe;
}

static inline uint64_t vk_hash_st_pipe_key(const FletchVkStPipeKey *k) {
    uint64_t a = 0u, b = 0u;
    memcpy(&a, k, 8u);
    memcpy(&b, (const uint8_t *)k + 8u, 8u);
    return vk_hash_mix64(vk_hash_mix64(0xcbf29ce484222325ULL, a), b);
}

static int vk_st_pipes_rehash(FLETCH_VK_WIN *win, size_t new_cap) {
    FletchVkStPipe *nt = calloc(new_cap, sizeof(FletchVkStPipe));
    if (nt == NULL) return 0;
    size_t mask = new_cap - 1u;
    for (size_t i = 0u; i < win->vk_st_pipes_cap; i++) {
        if (win->vk_st_pipes[i].state == 1u) {
            size_t idx = (size_t)win->vk_st_pipes[i].hash & mask;
            while (nt[idx].state == 1u) idx = (idx + 1u) & mask;
            nt[idx] = win->vk_st_pipes[i];
        }
    }
    free(win->vk_st_pipes);
    win->vk_st_pipes = nt;
    win->vk_st_pipes_cap = new_cap;
    win->vk_st_pipes_tomb = 0u;
    return 1;
}

static VkPipeline vk_get_2d_st_pipe(FLETCH_VK_WIN *win, uint8_t kind, uint32_t sh_slot, uint32_t sh_gen, int is_hdr, int is_msaa, uint32_t blend_mode, uint32_t stencil_mode) {
    uint32_t sm = stencil_mode <= 4u ? stencil_mode : 0u;
    uint32_t eff_bm = (sm == 1u) ? 7u : (blend_mode < 7u ? blend_mode : 0u);
    if (sm == 0u && eff_bm < 4u) {
        if (kind == 0u) {
            return is_hdr ? (is_msaa ? win->vk_pipe2d_msaa_hdr[eff_bm] : win->vk_pipe2d_hdr[eff_bm])
                          : (is_msaa ? win->vk_pipe2d_msaa[eff_bm] : win->vk_pipe2d[eff_bm]);
        }
        FletchVkShaderSlot *ss = &win->vk_shaders[sh_slot];
        VkPipeline *slot_p = is_hdr
            ? (is_msaa ? &ss->pipes_msaa_hdr[eff_bm] : &ss->pipes_hdr[eff_bm])
            : (is_msaa ? &ss->pipes_msaa[eff_bm] : &ss->pipes[eff_bm]);
        if (*slot_p == VK_NULL_HANDLE && ss->fs_mod != VK_NULL_HANDLE) {
            VkRenderPass rp = is_hdr ? (is_msaa ? win->vk_rp_hdr_msaa_load : win->vk_rp_hdr_load)
                                     : (is_msaa ? win->vk_rp_msaa_load : win->vk_rp_load);
            if (rp != VK_NULL_HANDLE) {
                VkSampleCountFlagBits samples = is_msaa ? win->vk_msaa_max : VK_SAMPLE_COUNT_1_BIT;
                *slot_p = vk_create_shader_pipe_rp_ex(win, ss->fs_mod, eff_bm, samples, rp, kind == 2u ? 1 : 0);
            }
        }
        return *slot_p;
    }
    FletchVkStPipeKey key = {
        .sh_slot = (kind == 0u) ? 0u : sh_slot,
        .sh_gen = (kind == 0u) ? 0u : sh_gen,
        .kind = kind,
        .blend_mode = (uint8_t)eff_bm,
        .stencil_mode = (uint8_t)sm,
        .is_hdr = (uint8_t)(is_hdr ? 1 : 0),
        .is_msaa = (uint8_t)(is_msaa ? 1 : 0),
    };
    uint64_t kh = vk_hash_st_pipe_key(&key);
    if (win->vk_st_pipes_cap > 0u) {
        size_t mask = win->vk_st_pipes_cap - 1u;
        size_t idx = (size_t)kh & mask;
        for (size_t p = 0u; p < win->vk_st_pipes_cap; p++) {
            FletchVkStPipe *e = &win->vk_st_pipes[idx];
            if (e->state == 0u) break;
            if (e->state == 1u && e->hash == kh && memcmp(&e->key, &key, sizeof(key)) == 0) {
                return e->pipe;
            }
            idx = (idx + 1u) & mask;
        }
    }
    VkRenderPass rp = is_hdr ? (is_msaa ? win->vk_rp_hdr_msaa_load : win->vk_rp_hdr_load)
                             : (is_msaa ? win->vk_rp_msaa_load : win->vk_rp_load);
    if (rp == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    VkSampleCountFlagBits samples = is_msaa ? win->vk_msaa_max : VK_SAMPLE_COUNT_1_BIT;
    VkPipeline pipe = VK_NULL_HANDLE;
    if (kind == 0u) {
        if (win->vk_vs2 == VK_NULL_HANDLE || win->vk_fs2 == VK_NULL_HANDLE) return VK_NULL_HANDLE;
        pipe = vk_create_builtin_2d_st_pipe(win, eff_bm, sm, samples, rp);
    } else {
        FletchVkShaderSlot *ss = &win->vk_shaders[sh_slot];
        if (ss->fs_mod == VK_NULL_HANDLE) return VK_NULL_HANDLE;
        pipe = vk_create_shader_pipe_rp_st(win, ss->fs_mod, eff_bm, samples, rp, kind == 2u ? 1 : 0, sm);
    }
    if (pipe == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    if (win->vk_st_pipes_cap == 0u || (win->vk_st_pipes_len + win->vk_st_pipes_tomb + 1u) * 10u >= win->vk_st_pipes_cap * 7u) {
        size_t nc = win->vk_st_pipes_cap == 0u ? 32u : ((win->vk_st_pipes_len * 2u >= win->vk_st_pipes_cap) ? (win->vk_st_pipes_cap * 2u) : win->vk_st_pipes_cap);
        if (!vk_st_pipes_rehash(win, nc)) { vkDestroyPipeline(win->vk_dev, pipe, NULL); return VK_NULL_HANDLE; }
    }
    {
        size_t mask = win->vk_st_pipes_cap - 1u;
        size_t idx = (size_t)kh & mask;
        while (win->vk_st_pipes[idx].state == 1u) idx = (idx + 1u) & mask;
        if (win->vk_st_pipes[idx].state == 2u && win->vk_st_pipes_tomb > 0u) win->vk_st_pipes_tomb--;
        win->vk_st_pipes[idx].hash = kh;
        win->vk_st_pipes[idx].state = 1u;
        win->vk_st_pipes[idx].key = key;
        win->vk_st_pipes[idx].pipe = pipe;
        win->vk_st_pipes_len += 1u;
    }
    return pipe;
}

static void vk_destroy_renderer(FLETCH_VK_WIN *win) {
    if (win->vk_dev == VK_NULL_HANDLE) return;
    (void)vk_drain_gpu(win);
    vk_destroy_swapchain(win);
    for (uint32_t i = 0u; i < FLETCH_VK_FRAMES_IN_FLIGHT; i++) {
        FletchVkFrame *f = &win->vk_frames[i];
        vk_reclaim_frame(win, f);
        free(f->retired_bufs); f->retired_bufs = NULL; f->retired_buf_cap = 0u;
        free(f->retired_imgs); f->retired_imgs = NULL; f->retired_img_cap = 0u;
        free(f->retired_fbs); f->retired_fbs = NULL; f->retired_fb_cap = 0u;
        free(f->retired_pipes); f->retired_pipes = NULL; f->retired_pipe_cap = 0u;
        free(f->retired_sh_mods); f->retired_sh_mods = NULL; f->retired_sh_mod_cap = 0u;
        free(f->retired_descs); f->retired_descs = NULL; f->retired_desc_cap = 0u;
        for (size_t pi = 0u; pi < f->desc_pool_len; pi++) {
            if (f->desc_pools[pi] != VK_NULL_HANDLE) vkDestroyDescriptorPool(win->vk_dev, f->desc_pools[pi], NULL);
        }
        free(f->desc_pools); f->desc_pools = NULL; f->desc_pool_len = 0u; f->desc_pool_cap = 0u; f->desc_pool_cur = 0u;
        if (f->arena_ptr != NULL) { vkUnmapMemory(win->vk_dev, f->arena_mem); f->arena_ptr = NULL; }
        free(f->s0_cache); f->s0_cache = NULL; f->s0_cache_cap = 0u; f->s0_cache_len = 0u;
        free(f->s1_cache); f->s1_cache = NULL; f->s1_cache_cap = 0u; f->s1_cache_len = 0u;
        if (f->inst_ptr != NULL) { vkUnmapMemory(win->vk_dev, f->inst_mem); f->inst_ptr = NULL; }
        if (f->inst_buf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, f->inst_buf, NULL); f->inst_buf = VK_NULL_HANDLE; }
        if (f->inst_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, f->inst_mem, NULL); f->inst_mem = VK_NULL_HANDLE; }
        f->inst_cap = 0u; f->inst_off = 0u; f->inst_window = 0u;
        if (f->arena_buf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, f->arena_buf, NULL); f->arena_buf = VK_NULL_HANDLE; }
        if (f->arena_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, f->arena_mem, NULL); f->arena_mem = VK_NULL_HANDLE; }
        f->arena_cap = 0u; f->arena_off = 0u; f->arena_zero_ready = 0u;
        if (f->vb2d_ptr != NULL) { vkUnmapMemory(win->vk_dev, f->vb2d_mem); f->vb2d_ptr = NULL; }
        if (f->vb2d_buf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, f->vb2d_buf, NULL); f->vb2d_buf = VK_NULL_HANDLE; }
        if (f->vb2d_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, f->vb2d_mem, NULL); f->vb2d_mem = VK_NULL_HANDLE; }
        f->vb2d_cap = 0u; f->vb2d_off = 0u;
        if (f->ib2d_ptr != NULL) { vkUnmapMemory(win->vk_dev, f->ib2d_mem); f->ib2d_ptr = NULL; }
        if (f->ib2d_buf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, f->ib2d_buf, NULL); f->ib2d_buf = VK_NULL_HANDLE; }
        if (f->ib2d_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, f->ib2d_mem, NULL); f->ib2d_mem = VK_NULL_HANDLE; }
        f->ib2d_cap = 0u; f->ib2d_off = 0u;
        if (f->sem_acq != VK_NULL_HANDLE) { vkDestroySemaphore(win->vk_dev, f->sem_acq, NULL); f->sem_acq = VK_NULL_HANDLE; }
        if (f->fence != VK_NULL_HANDLE) { vkDestroyFence(win->vk_dev, f->fence, NULL); f->fence = VK_NULL_HANDLE; }
        f->cb = VK_NULL_HANDLE;
        if (f->cmd_pool != VK_NULL_HANDLE) { vkDestroyCommandPool(win->vk_dev, f->cmd_pool, NULL); f->cmd_pool = VK_NULL_HANDLE; }
    }
    free(win->staged_2d_cmds);
    win->staged_2d_cmds = NULL;
    win->staged_2d_cmd_len = 0u;
    win->staged_2d_cmd_cap = 0u;
    if (win->vk_shaders != NULL) {
        for (size_t i = 0u; i < win->vk_sh_len; i++) {
            for (int b = 0; b < 4; b++) {
                if (win->vk_shaders[i].pipes[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders[i].pipes[b], NULL);
                if (win->vk_shaders[i].pipes_msaa[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders[i].pipes_msaa[b], NULL);
                if (win->vk_shaders[i].pipes_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders[i].pipes_hdr[b], NULL);
                if (win->vk_shaders[i].pipes_msaa_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders[i].pipes_msaa_hdr[b], NULL);
            }
            if (win->vk_shaders[i].fs_mod != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, win->vk_shaders[i].fs_mod, NULL);
        }
        free(win->vk_shaders); win->vk_shaders = NULL;
    }
    if (win->vk_st_pipes != NULL) {
        for (size_t i = 0u; i < win->vk_st_pipes_cap; i++) {
            if (win->vk_st_pipes[i].state == 1u && win->vk_st_pipes[i].pipe != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_st_pipes[i].pipe, NULL);
        }
        free(win->vk_st_pipes); win->vk_st_pipes = NULL;
    }
    win->vk_st_pipes_len = 0u; win->vk_st_pipes_tomb = 0u; win->vk_st_pipes_cap = 0u;
    free(win->vk_sh_free); win->vk_sh_free = NULL;
    if (win->vk_shaders_3d != NULL) {
        for (size_t i = 0u; i < win->vk_sh3d_len; i++) {
            for (int b = 0; b < 4; b++) {
                if (win->vk_shaders_3d[i].pipes[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes[b], NULL);
                if (win->vk_shaders_3d[i].pipes_inst[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_inst[b], NULL);
                if (win->vk_shaders_3d[i].pipes_skin_inst[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_skin_inst[b], NULL);
                if (win->vk_shaders_3d[i].pipes_msaa[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_msaa[b], NULL);
                if (win->vk_shaders_3d[i].pipes_inst_msaa[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_inst_msaa[b], NULL);
                if (win->vk_shaders_3d[i].pipes_skin_inst_msaa[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_skin_inst_msaa[b], NULL);
                if (win->vk_shaders_3d[i].pipes_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_hdr[b], NULL);
                if (win->vk_shaders_3d[i].pipes_inst_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_inst_hdr[b], NULL);
                if (win->vk_shaders_3d[i].pipes_skin_inst_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_skin_inst_hdr[b], NULL);
                if (win->vk_shaders_3d[i].pipes_msaa_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_msaa_hdr[b], NULL);
                if (win->vk_shaders_3d[i].pipes_inst_msaa_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_inst_msaa_hdr[b], NULL);
                if (win->vk_shaders_3d[i].pipes_skin_inst_msaa_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_skin_inst_msaa_hdr[b], NULL);
            }
            if (win->vk_shaders_3d[i].pipe_shadow != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipe_shadow, NULL);
            if (win->vk_shaders_3d[i].pipe_shadow_inst != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipe_shadow_inst, NULL);
            if (win->vk_shaders_3d[i].pipe_shadow_skin_inst != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipe_shadow_skin_inst, NULL);
            if (win->vk_shaders_3d[i].vs_mod != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, win->vk_shaders_3d[i].vs_mod, NULL);
            if (win->vk_shaders_3d[i].vsi_mod != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, win->vk_shaders_3d[i].vsi_mod, NULL);
            if (win->vk_shaders_3d[i].vsi_skin_mod != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, win->vk_shaders_3d[i].vsi_skin_mod, NULL);
            if (win->vk_shaders_3d[i].fs_mod != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, win->vk_shaders_3d[i].fs_mod, NULL);
        }
        free(win->vk_shaders_3d); win->vk_shaders_3d = NULL;
    }
    free(win->vk_sh3d_free); win->vk_sh3d_free = NULL;
    if (win->vk_dyn_pipes != NULL) {
        for (size_t i = 0u; i < win->vk_dyn_pipes_cap; i++) {
            if (win->vk_dyn_pipes[i].state == 1u && win->vk_dyn_pipes[i].pipe != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_dyn_pipes[i].pipe, NULL);
        }
        free(win->vk_dyn_pipes); win->vk_dyn_pipes = NULL;
    }
    win->vk_dyn_pipes_len = 0u; win->vk_dyn_pipes_tomb = 0u; win->vk_dyn_pipes_cap = 0u;
    if (win->vk_vs3 != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_vs3, NULL); win->vk_vs3 = VK_NULL_HANDLE; }
    if (win->vk_vs3i != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_vs3i, NULL); win->vk_vs3i = VK_NULL_HANDLE; }
    if (win->vk_vs3_skin_inst != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_vs3_skin_inst, NULL); win->vk_vs3_skin_inst = VK_NULL_HANDLE; }
    if (win->vk_fs3 != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_fs3, NULL); win->vk_fs3 = VK_NULL_HANDLE; }
    if (win->vk_fs3_opaque != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_fs3_opaque, NULL); win->vk_fs3_opaque = VK_NULL_HANDLE; }
    if (win->vk_vs2 != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_vs2, NULL); win->vk_vs2 = VK_NULL_HANDLE; }
    if (win->vk_fs2 != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_fs2, NULL); win->vk_fs2 = VK_NULL_HANDLE; }
    if (win->vk_depth_res_pipe != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_depth_res_pipe, NULL); win->vk_depth_res_pipe = VK_NULL_HANDLE; }
    if (win->vk_depth_res_layout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(win->vk_dev, win->vk_depth_res_layout, NULL); win->vk_depth_res_layout = VK_NULL_HANDLE; }
    if (win->vk_depth_res_dsl != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(win->vk_dev, win->vk_depth_res_dsl, NULL); win->vk_depth_res_dsl = VK_NULL_HANDLE; }
    if (win->vk_shaderc_opts != NULL) { shaderc_compile_options_release(win->vk_shaderc_opts); win->vk_shaderc_opts = NULL; }
    if (win->vk_shaderc != NULL) { shaderc_compiler_release(win->vk_shaderc); win->vk_shaderc = NULL; }
    if (win->vk_sh_vs != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_sh_vs, NULL); win->vk_sh_vs = VK_NULL_HANDLE; }
    if (win->vk_sh_quad_vs != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_sh_quad_vs, NULL); win->vk_sh_quad_vs = VK_NULL_HANDLE; }
    if (win->vk_sh_layout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(win->vk_dev, win->vk_sh_layout, NULL); win->vk_sh_layout = VK_NULL_HANDLE; }
    if (win->vk_sh_dsl != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(win->vk_dev, win->vk_sh_dsl, NULL); win->vk_sh_dsl = VK_NULL_HANDLE; }
    if (win->vk_screen_grab_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_screen_grab_view, NULL); win->vk_screen_grab_view = VK_NULL_HANDLE; }
    if (win->vk_screen_grab_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_screen_grab_img, NULL); win->vk_screen_grab_img = VK_NULL_HANDLE; }
    if (win->vk_screen_grab_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_screen_grab_mem, NULL); win->vk_screen_grab_mem = VK_NULL_HANDLE; }
    win->vk_screen_grab_w = 0u; win->vk_screen_grab_h = 0u; win->vk_screen_grab_fmt = VK_FORMAT_UNDEFINED; win->vk_screen_grab_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (win->vk_rt != NULL) {
        for (size_t i = 0u; i < win->vk_rt_len; i++) {
            if (win->vk_rt[i].depth_res_fb != VK_NULL_HANDLE) vkDestroyFramebuffer(win->vk_dev, win->vk_rt[i].depth_res_fb, NULL);
            if (win->vk_rt[i].fb != VK_NULL_HANDLE) vkDestroyFramebuffer(win->vk_dev, win->vk_rt[i].fb, NULL);
            if (win->vk_rt[i].msaa_depth_sample_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_rt[i].msaa_depth_sample_view, NULL);
            if (win->vk_rt[i].msaa_depth_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_rt[i].msaa_depth_view, NULL);
            if (win->vk_rt[i].msaa_depth_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_rt[i].msaa_depth_img, NULL);
            if (win->vk_rt[i].msaa_depth_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_rt[i].msaa_depth_mem, NULL);
            if (win->vk_rt[i].msaa_color_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_rt[i].msaa_color_view, NULL);
            if (win->vk_rt[i].msaa_color_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_rt[i].msaa_color_img, NULL);
            if (win->vk_rt[i].msaa_color_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_rt[i].msaa_color_mem, NULL);
            if (win->vk_rt[i].depth_fb_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_rt[i].depth_fb_view, NULL);
            if (win->vk_rt[i].depth_tex_gen == 0u) {
                if (win->vk_rt[i].depth_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_rt[i].depth_view, NULL);
                if (win->vk_rt[i].depth_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_rt[i].depth_img, NULL);
                if (win->vk_rt[i].depth_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_rt[i].depth_mem, NULL);
            }
        }
        free(win->vk_rt); win->vk_rt = NULL;
    }
    free(win->vk_rt_free); win->vk_rt_free = NULL;
    if (win->vk_tex != NULL) {
        for (size_t i = 0u; i < win->vk_tex_len; i++) {
            if (win->vk_tex[i].view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_tex[i].view, NULL);
            if (win->vk_tex[i].image != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_tex[i].image, NULL);
            vk_free_alloc(win, win->vk_tex[i].alloc);
        }
        free(win->vk_tex); win->vk_tex = NULL;
    }
    free(win->vk_tex_free); win->vk_tex_free = NULL;
    if (win->vk_meshes != NULL) {
        for (size_t i = 0u; i < win->vk_mesh_len; i++) {
            if (!win->vk_meshes[i].is_dynamic) {
                if (win->vk_meshes[i].ibuf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, win->vk_meshes[i].ibuf, NULL);
                vk_free_alloc(win, win->vk_meshes[i].ialloc);
                if (win->vk_meshes[i].vbuf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, win->vk_meshes[i].vbuf, NULL);
                vk_free_alloc(win, win->vk_meshes[i].valloc);
            }
            if (win->vk_meshes[i].tbuf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, win->vk_meshes[i].tbuf, NULL);
            vk_free_alloc(win, win->vk_meshes[i].talloc);
            if (win->vk_meshes[i].sbuf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, win->vk_meshes[i].sbuf, NULL);
            vk_free_alloc(win, win->vk_meshes[i].salloc);
            for (uint32_t fi = 0u; fi < FLETCH_VK_FRAMES_IN_FLIGHT; fi++) {
                if (win->vk_meshes[i].dyn_vbuf[fi] != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, win->vk_meshes[i].dyn_vbuf[fi], NULL);
                vk_free_alloc(win, win->vk_meshes[i].dyn_valloc[fi]);
                if (win->vk_meshes[i].dyn_ibuf[fi] != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, win->vk_meshes[i].dyn_ibuf[fi], NULL);
                vk_free_alloc(win, win->vk_meshes[i].dyn_ialloc[fi]);
            }
        }
        free(win->vk_meshes); win->vk_meshes = NULL;
    }
    free(win->vk_mesh_free); win->vk_mesh_free = NULL;
    if (win->vk_white.view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_white.view, NULL);
    if (win->vk_white.image != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_white.image, NULL);
    vk_free_alloc(win, win->vk_white.alloc);
    if (win->vk_fb != VK_NULL_HANDLE) vkDestroyFramebuffer(win->vk_dev, win->vk_fb, NULL);
    if (win->vk_depth_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_depth_view, NULL);
    if (win->vk_depth_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_depth_img, NULL);
    if (win->vk_depth_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_depth_mem, NULL);
    if (win->vk_color_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_color_view, NULL);
    if (win->vk_color_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_color_img, NULL);
    if (win->vk_color_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_color_mem, NULL);
    if (win->vk_shadow_fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(win->vk_dev, win->vk_shadow_fb, NULL); win->vk_shadow_fb = VK_NULL_HANDLE; }
    if (win->vk_shadow_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_shadow_view, NULL); win->vk_shadow_view = VK_NULL_HANDLE; }
    if (win->vk_shadow_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_shadow_img, NULL); win->vk_shadow_img = VK_NULL_HANDLE; }
    if (win->vk_shadow_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_shadow_mem, NULL); win->vk_shadow_mem = VK_NULL_HANDLE; }
    if (win->vk_dummy_shadow_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_dummy_shadow_view, NULL); win->vk_dummy_shadow_view = VK_NULL_HANDLE; }
    if (win->vk_dummy_shadow_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_dummy_shadow_img, NULL); win->vk_dummy_shadow_img = VK_NULL_HANDLE; }
    if (win->vk_dummy_shadow_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_dummy_shadow_mem, NULL); win->vk_dummy_shadow_mem = VK_NULL_HANDLE; }
    if (win->vk_fb_tb_ptr != NULL) { vkUnmapMemory(win->vk_dev, win->vk_fb_tb_mem); win->vk_fb_tb_ptr = NULL; }
    if (win->vk_fb_tb != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_fb_tb, NULL); win->vk_fb_tb = VK_NULL_HANDLE; }
    if (win->vk_fb_tb_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_fb_tb_mem, NULL); win->vk_fb_tb_mem = VK_NULL_HANDLE; }
    win->vk_fb_tb_cap = 0u; win->vk_fb_tb_count = 0u;
    free(win->vk_pending_tangs); win->vk_pending_tangs = NULL; win->vk_pending_tang_count = 0u; win->vk_pending_tang_cap = 0u;
    if (win->vk_dummy_inst_buf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_dummy_inst_buf, NULL); win->vk_dummy_inst_buf = VK_NULL_HANDLE; }
    if (win->vk_dummy_inst_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_dummy_inst_mem, NULL); win->vk_dummy_inst_mem = VK_NULL_HANDLE; }
    if (win->vk_dummy_bones_buf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_dummy_bones_buf, NULL); win->vk_dummy_bones_buf = VK_NULL_HANDLE; }
    if (win->vk_dummy_bones_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_dummy_bones_mem, NULL); win->vk_dummy_bones_mem = VK_NULL_HANDLE; }
    if (win->vk_dummy_ubo != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_dummy_ubo, NULL); win->vk_dummy_ubo = VK_NULL_HANDLE; }
    if (win->vk_dummy_ubo_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_dummy_ubo_mem, NULL); win->vk_dummy_ubo_mem = VK_NULL_HANDLE; }
    for (int i = 0; i < 4; i++) {
        if (win->vk_pipe2d[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe2d[i], NULL);
        if (win->vk_pipe3d[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d[i], NULL);
        if (win->vk_pipe3d_inst[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst[i], NULL);
        if (win->vk_pipe3d_skin_inst[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_skin_inst[i], NULL);
        if (win->vk_pipe2d_msaa[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_msaa[i], NULL);
        if (win->vk_pipe3d_msaa[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_msaa[i], NULL);
        if (win->vk_pipe3d_inst_msaa[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_msaa[i], NULL);
        if (win->vk_pipe3d_skin_inst_msaa[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_skin_inst_msaa[i], NULL);
        if (win->vk_pipe2d_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_hdr[i], NULL);
        if (win->vk_pipe3d_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_hdr[i], NULL);
        if (win->vk_pipe3d_inst_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_hdr[i], NULL);
        if (win->vk_pipe3d_skin_inst_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_skin_inst_hdr[i], NULL);
        if (win->vk_pipe2d_msaa_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_msaa_hdr[i], NULL);
        if (win->vk_pipe3d_msaa_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_msaa_hdr[i], NULL);
        if (win->vk_pipe3d_inst_msaa_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_msaa_hdr[i], NULL);
        if (win->vk_pipe3d_skin_inst_msaa_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_skin_inst_msaa_hdr[i], NULL);
    }
    if (win->vk_pipe_sky != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky, NULL);
    if (win->vk_pipe_sky_msaa != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_msaa, NULL);
    if (win->vk_pipe_sky_hdr != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_hdr, NULL);
    if (win->vk_pipe_sky_msaa_hdr != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_msaa_hdr, NULL);
    if (win->vk_pipe_shadow != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_shadow, NULL);
    if (win->vk_pipe_shadow_inst != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_shadow_inst, NULL);
    if (win->vk_pipe_shadow_skin_inst != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_shadow_skin_inst, NULL);
    for (int i = 0; i < 30; i++) {
        if (win->vk_samplers[i] != VK_NULL_HANDLE) vkDestroySampler(win->vk_dev, win->vk_samplers[i], NULL);
    }
    if (win->vk_shadow_sampler != VK_NULL_HANDLE) vkDestroySampler(win->vk_dev, win->vk_shadow_sampler, NULL);
    if (win->vk_env_sampler != VK_NULL_HANDLE) vkDestroySampler(win->vk_dev, win->vk_env_sampler, NULL);
    if (win->vk_pipe_layout_3d != VK_NULL_HANDLE) vkDestroyPipelineLayout(win->vk_dev, win->vk_pipe_layout_3d, NULL);
    if (win->vk_pipe_layout != VK_NULL_HANDLE) vkDestroyPipelineLayout(win->vk_dev, win->vk_pipe_layout, NULL);
    if (win->vk_rp_clear != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_clear, NULL);
    if (win->vk_rp_load != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_load, NULL);
    if (win->vk_rp_msaa_clear != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_clear, NULL);
    if (win->vk_rp_msaa_load != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_load, NULL);
    if (win->vk_rp_hdr_clear != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_clear, NULL);
    if (win->vk_rp_hdr_load != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_load, NULL);
    if (win->vk_rp_hdr_msaa_clear != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_msaa_clear, NULL);
    if (win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_msaa_load, NULL);
    if (win->vk_rp_shadow_clear != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_shadow_clear, NULL);
    if (win->vk_rp_shadow_load != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_shadow_load, NULL);
    if (win->vk_rp_depth_res != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_depth_res, NULL);
    if (win->vk_desc_pool != VK_NULL_HANDLE) vkDestroyDescriptorPool(win->vk_dev, win->vk_desc_pool, NULL);
    if (win->vk_env_dsl != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(win->vk_dev, win->vk_env_dsl, NULL);
    if (win->vk_dsl != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(win->vk_dev, win->vk_dsl, NULL);
    if (win->vk_once_fence != VK_NULL_HANDLE) { vkDestroyFence(win->vk_dev, win->vk_once_fence, NULL); win->vk_once_fence = VK_NULL_HANDLE; }
    win->vk_once_cb = VK_NULL_HANDLE;
    if (win->vk_cmd_pool != VK_NULL_HANDLE) vkDestroyCommandPool(win->vk_dev, win->vk_cmd_pool, NULL);
    if (win->vk_slabs != NULL) {
        for (size_t i = 0u; i < win->vk_slab_len; i++) {
            if (win->vk_slabs[i].mapped != NULL && win->vk_slabs[i].mem != VK_NULL_HANDLE) {
                vkUnmapMemory(win->vk_dev, win->vk_slabs[i].mem);
            }
            if (win->vk_slabs[i].mem != VK_NULL_HANDLE) {
                vkFreeMemory(win->vk_dev, win->vk_slabs[i].mem, NULL);
            }
            free(win->vk_slabs[i].free_list);
        }
        free(win->vk_slabs);
        win->vk_slabs = NULL;
        win->vk_slab_len = 0u;
        win->vk_slab_cap = 0u;
    }
    if (win->vk_pipe_cache != VK_NULL_HANDLE) {
        vkDestroyPipelineCache(win->vk_dev, win->vk_pipe_cache, NULL);
        win->vk_pipe_cache = VK_NULL_HANDLE;
    }
    vkDestroyDevice(win->vk_dev, NULL);
    win->vk_dev = VK_NULL_HANDLE;
    win->vk_ready = 0;
}

static int vk_has_dev_ext(VkPhysicalDevice phys, const char *want) {
    uint32_t count = 0u;
    if (vkEnumerateDeviceExtensionProperties(phys, NULL, &count, NULL) != VK_SUCCESS || count == 0u) return 0;
    VkExtensionProperties *exts = calloc(count, sizeof(VkExtensionProperties));
    if (exts == NULL) return 0;
    int found = 0;
    if (vkEnumerateDeviceExtensionProperties(phys, NULL, &count, exts) == VK_SUCCESS) {
        for (uint32_t i = 0u; i < count; i++) {
            if (strcmp(exts[i].extensionName, want) == 0) { found = 1; break; }
        }
    }
    free(exts);
    return found;
}

static int vk_init_renderer(FLETCH_VK_WIN *win, VkPhysicalDevice phys, uint32_t qfam) {
    win->vk_phys = phys;
    win->vk_qfam = qfam;
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = qfam,
        .queueCount = 1u,
        .pQueuePriorities = &prio,
    };
    const char *dev_exts[1] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    int want_sc = FLETCH_VK_WANT_SC(win, phys);
    VkPhysicalDeviceFeatures phys_feats;
    vkGetPhysicalDeviceFeatures(phys, &phys_feats);
    VkPhysicalDeviceFeatures en_feats;
    memset(&en_feats, 0, sizeof(en_feats));
    en_feats.textureCompressionBC = phys_feats.textureCompressionBC;
    en_feats.textureCompressionASTC_LDR = phys_feats.textureCompressionASTC_LDR;
    en_feats.samplerAnisotropy = phys_feats.samplerAnisotropy;
    VkDeviceCreateInfo dci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1u,
        .pQueueCreateInfos = &qci,
        .enabledExtensionCount = want_sc ? 1u : 0u,
        .ppEnabledExtensionNames = want_sc ? dev_exts : NULL,
        .pEnabledFeatures = &en_feats,
    };
    if (vkCreateDevice(phys, &dci, NULL, &win->vk_dev) != VK_SUCCESS) return 0;
    {
        VkPipelineCacheCreateInfo pcci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO };
        if (vkCreatePipelineCache(win->vk_dev, &pcci, NULL, &win->vk_pipe_cache) != VK_SUCCESS) {
            win->vk_pipe_cache = VK_NULL_HANDLE;
        }
    }
    win->vk_bc_ok = phys_feats.textureCompressionBC ? 1 : 0;
    win->vk_astc_ok = phys_feats.textureCompressionASTC_LDR ? 1 : 0;
    win->vk_aniso_ok = phys_feats.samplerAnisotropy ? 1 : 0;
    vkGetPhysicalDeviceMemoryProperties(phys, &win->vk_mem_props);
    win->vk_mem_props_valid = 1;
    VkPhysicalDeviceProperties dev_props;
    vkGetPhysicalDeviceProperties(phys, &dev_props);
    win->vk_max_aniso = (win->vk_aniso_ok && dev_props.limits.maxSamplerAnisotropy >= 1.0f)
        ? dev_props.limits.maxSamplerAnisotropy : 1.0f;
    win->vk_max_img_dim = dev_props.limits.maxImageDimension2D > 0u ? dev_props.limits.maxImageDimension2D : 2048u;
    win->vk_max_fb_w = dev_props.limits.maxFramebufferWidth > 0u ? dev_props.limits.maxFramebufferWidth : 2048u;
    win->vk_max_fb_h = dev_props.limits.maxFramebufferHeight > 0u ? dev_props.limits.maxFramebufferHeight : 2048u;
    win->vk_ubo_align = vk_max_align(16u, dev_props.limits.minUniformBufferOffsetAlignment);
    win->vk_ssbo_align = vk_max_align(16u, dev_props.limits.minStorageBufferOffsetAlignment);
    win->vk_copy_align = vk_max_align(16u, dev_props.limits.optimalBufferCopyOffsetAlignment);
    win->vk_sc_enabled = want_sc;
    vkGetDeviceQueue(win->vk_dev, qfam, 0u, &win->vk_queue);

    const VkFormat depth_cands[3] = {
        VK_FORMAT_D32_SFLOAT_S8_UINT,
        VK_FORMAT_D24_UNORM_S8_UINT,
        VK_FORMAT_D32_SFLOAT,
    };
    const VkFormatFeatureFlags depth_xfer =
        VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT |
        VK_FORMAT_FEATURE_TRANSFER_SRC_BIT |
        VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    VkFormatProperties fp;
    memset(&fp, 0, sizeof(fp));
    win->vk_depth_fmt = VK_FORMAT_D32_SFLOAT;
    int picked_depth = 0;
    for (int di = 0; di < 3; di++) {
        VkFormatProperties cfp;
        vkGetPhysicalDeviceFormatProperties(phys, depth_cands[di], &cfp);
        if ((cfp.optimalTilingFeatures & depth_xfer) == depth_xfer) {
            win->vk_depth_fmt = depth_cands[di];
            fp = cfp;
            picked_depth = 1;
            break;
        }
    }
    if (!picked_depth) {
        for (int di = 0; di < 3; di++) {
            VkFormatProperties cfp;
            vkGetPhysicalDeviceFormatProperties(phys, depth_cands[di], &cfp);
            if ((cfp.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0u) {
                win->vk_depth_fmt = depth_cands[di];
                fp = cfp;
                break;
            }
        }
    }
    win->vk_depth_sampled_ok = ((fp.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0u) ? 1 : 0;
    VkFormatProperties hdr_fp;
    vkGetPhysicalDeviceFormatProperties(phys, VK_FORMAT_R16G16B16A16_SFLOAT, &hdr_fp);
    VkFormatFeatureFlags hdr_need = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
        VK_FORMAT_FEATURE_TRANSFER_SRC_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    win->vk_hdr_ok = ((hdr_fp.optimalTilingFeatures & hdr_need) == hdr_need) ? 1 : 0;

    VkCommandPoolCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = qfam,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
    };
    if (vkCreateCommandPool(win->vk_dev, &cpci, NULL, &win->vk_cmd_pool) != VK_SUCCESS) goto fail;
    VkCommandBufferAllocateInfo oai = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = win->vk_cmd_pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1u,
    };
    if (vkAllocateCommandBuffers(win->vk_dev, &oai, &win->vk_once_cb) != VK_SUCCESS) goto fail;
    VkFenceCreateInfo fci = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
    if (vkCreateFence(win->vk_dev, &fci, NULL, &win->vk_once_fence) != VK_SUCCESS) goto fail;

    VkFenceCreateInfo fci_sig = {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = VK_FENCE_CREATE_SIGNALED_BIT,
    };
    VkSemaphoreCreateInfo smci_init = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
    for (uint32_t i = 0u; i < FLETCH_VK_FRAMES_IN_FLIGHT; i++) {
        FletchVkFrame *f = &win->vk_frames[i];
        VkCommandPoolCreateInfo fcp = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .queueFamilyIndex = qfam,
            .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
        };
        if (vkCreateCommandPool(win->vk_dev, &fcp, NULL, &f->cmd_pool) != VK_SUCCESS) goto fail;
        VkCommandBufferAllocateInfo fai = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = f->cmd_pool,
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1u,
        };
        if (vkAllocateCommandBuffers(win->vk_dev, &fai, &f->cb) != VK_SUCCESS) goto fail;
        if (vkCreateFence(win->vk_dev, &fci_sig, NULL, &f->fence) != VK_SUCCESS) goto fail;
        if (vkCreateSemaphore(win->vk_dev, &smci_init, NULL, &f->sem_acq) != VK_SUCCESS) goto fail;
        if (!vk_add_frame_desc_pool(win, f)) goto fail;
    }

    VkDescriptorSetLayoutBinding bindings[2] = {
        { .binding = 0u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
    };
    VkDescriptorSetLayoutCreateInfo dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 2u,
        .pBindings = bindings,
    };
    if (vkCreateDescriptorSetLayout(win->vk_dev, &dslci, NULL, &win->vk_dsl) != VK_SUCCESS) goto fail;

    VkDescriptorSetLayoutBinding env_bindings[16] = {
        { .binding = 0u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 2u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT },
        { .binding = 3u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 4u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 5u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 6u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 7u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 8u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 9u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 10u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 11u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 12u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 13u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 14u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 15u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT },
    };
    VkDescriptorSetLayoutCreateInfo env_dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 16u,
        .pBindings = env_bindings,
    };
    if (vkCreateDescriptorSetLayout(win->vk_dev, &env_dslci, NULL, &win->vk_env_dsl) != VK_SUCCESS) goto fail;

    VkDescriptorPoolSize pools[4] = {
        { .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 2048u },
        { .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = 2048u },
        { .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 2048u },
        { .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 64u },
    };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
        .maxSets = 2048u,
        .poolSizeCount = 4u,
        .pPoolSizes = pools,
    };
    if (vkCreateDescriptorPool(win->vk_dev, &dpci, NULL, &win->vk_desc_pool) != VK_SUCCESS) goto fail;

    VkPushConstantRange pcr = { .stageFlags = VK_SHADER_STAGE_VERTEX_BIT, .offset = 0u, .size = 8u };
    VkPipelineLayoutCreateInfo plci = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1u,
        .pSetLayouts = &win->vk_dsl,
        .pushConstantRangeCount = 1u,
        .pPushConstantRanges = &pcr,
    };
    if (vkCreatePipelineLayout(win->vk_dev, &plci, NULL, &win->vk_pipe_layout) != VK_SUCCESS) goto fail;

    VkDescriptorSetLayout dsls3d[2] = { win->vk_dsl, win->vk_env_dsl };
    VkPipelineLayoutCreateInfo plci3d = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2u,
        .pSetLayouts = dsls3d,
        .pushConstantRangeCount = 1u,
        .pPushConstantRanges = &pcr,
    };
    if (vkCreatePipelineLayout(win->vk_dev, &plci3d, NULL, &win->vk_pipe_layout_3d) != VK_SUCCESS) goto fail;

    VkSampleCountFlags sc_mask = dev_props.limits.framebufferColorSampleCounts & dev_props.limits.framebufferDepthSampleCounts;
    if ((sc_mask & VK_SAMPLE_COUNT_4_BIT) != 0u) win->vk_msaa_max = VK_SAMPLE_COUNT_4_BIT;
    else if ((sc_mask & VK_SAMPLE_COUNT_2_BIT) != 0u) win->vk_msaa_max = VK_SAMPLE_COUNT_2_BIT;
    else win->vk_msaa_max = VK_SAMPLE_COUNT_1_BIT;

    win->vk_rp_clear = vk_create_rp(win, 0);
    win->vk_rp_load = vk_create_rp(win, 1);
    win->vk_rp_shadow_clear = vk_create_shadow_rp(win, 0);
    win->vk_rp_shadow_load = vk_create_shadow_rp(win, 1);
    if (win->vk_rp_clear == VK_NULL_HANDLE || win->vk_rp_load == VK_NULL_HANDLE ||
        win->vk_rp_shadow_clear == VK_NULL_HANDLE || win->vk_rp_shadow_load == VK_NULL_HANDLE) goto fail;
    if (win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
        win->vk_rp_msaa_clear = vk_create_rp_ex(win, 0, win->vk_msaa_max);
        win->vk_rp_msaa_load = vk_create_rp_ex(win, 1, win->vk_msaa_max);
        if (win->vk_rp_msaa_clear == VK_NULL_HANDLE || win->vk_rp_msaa_load == VK_NULL_HANDLE) {
            if (win->vk_rp_msaa_clear != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_clear, NULL); win->vk_rp_msaa_clear = VK_NULL_HANDLE; }
            if (win->vk_rp_msaa_load != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_load, NULL); win->vk_rp_msaa_load = VK_NULL_HANDLE; }
            win->vk_msaa_max = VK_SAMPLE_COUNT_1_BIT;
        }
    }
    if (win->vk_hdr_ok) {
        win->vk_rp_hdr_clear = vk_create_rp_fmt(win, VK_FORMAT_R16G16B16A16_SFLOAT, 0, VK_SAMPLE_COUNT_1_BIT);
        win->vk_rp_hdr_load = vk_create_rp_fmt(win, VK_FORMAT_R16G16B16A16_SFLOAT, 1, VK_SAMPLE_COUNT_1_BIT);
        if (win->vk_rp_hdr_clear == VK_NULL_HANDLE || win->vk_rp_hdr_load == VK_NULL_HANDLE) {
            if (win->vk_rp_hdr_clear != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_clear, NULL); win->vk_rp_hdr_clear = VK_NULL_HANDLE; }
            if (win->vk_rp_hdr_load != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_load, NULL); win->vk_rp_hdr_load = VK_NULL_HANDLE; }
            win->vk_hdr_ok = 0;
        } else if (win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
            win->vk_rp_hdr_msaa_clear = vk_create_rp_fmt(win, VK_FORMAT_R16G16B16A16_SFLOAT, 0, win->vk_msaa_max);
            win->vk_rp_hdr_msaa_load = vk_create_rp_fmt(win, VK_FORMAT_R16G16B16A16_SFLOAT, 1, win->vk_msaa_max);
            if (win->vk_rp_hdr_msaa_clear == VK_NULL_HANDLE || win->vk_rp_hdr_msaa_load == VK_NULL_HANDLE) {
                if (win->vk_rp_hdr_msaa_clear != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_msaa_clear, NULL); win->vk_rp_hdr_msaa_clear = VK_NULL_HANDLE; }
                if (win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_msaa_load, NULL); win->vk_rp_hdr_msaa_load = VK_NULL_HANDLE; }
            }
        }
    }

    static const float kAnisoLevels[5] = { 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };
    for (uint32_t fi = 0u; fi < 3u; fi++) {
        for (uint32_t wi = 0u; wi < 2u; wi++) {
            for (uint32_t ab = 0u; ab < 5u; ab++) {
                VkFilter flt = (fi >= 1u) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
                VkSamplerMipmapMode mmm = (fi == 2u) ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
                VkSamplerAddressMode am = (wi != 0u) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
                float want_aniso = kAnisoLevels[ab];
                VkBool32 use_aniso = (win->vk_aniso_ok && ab > 0u) ? VK_TRUE : VK_FALSE;
                float max_a = use_aniso ? (want_aniso < win->vk_max_aniso ? want_aniso : win->vk_max_aniso) : 1.0f;
                VkSamplerCreateInfo sci = {
                    .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
                    .magFilter = flt,
                    .minFilter = flt,
                    .mipmapMode = mmm,
                    .addressModeU = am,
                    .addressModeV = am,
                    .addressModeW = am,
                    .anisotropyEnable = use_aniso,
                    .maxAnisotropy = max_a,
                    .maxLod = (fi == 2u) ? VK_LOD_CLAMP_NONE : 0.0f,
                };
                if (vkCreateSampler(win->vk_dev, &sci, NULL, &win->vk_samplers[(fi * 2u + wi) * 5u + ab]) != VK_SUCCESS) goto fail;
            }
        }
    }
    VkSamplerCreateInfo sh_sci = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_NEAREST,
        .minFilter = VK_FILTER_NEAREST,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
    };
    if (vkCreateSampler(win->vk_dev, &sh_sci, NULL, &win->vk_shadow_sampler) != VK_SUCCESS) goto fail;
    VkSamplerCreateInfo env_sci = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .maxLod = VK_LOD_CLAMP_NONE,
    };
    if (vkCreateSampler(win->vk_dev, &env_sci, NULL, &win->vk_env_sampler) != VK_SUCCESS) goto fail;

    if (win->vk_shaderc == NULL) win->vk_shaderc = shaderc_compiler_initialize();
    if (win->vk_shaderc == NULL) goto fail;
    if (win->vk_shaderc_opts == NULL) {
        win->vk_shaderc_opts = shaderc_compile_options_initialize();
        if (win->vk_shaderc_opts != NULL) {
            shaderc_compile_options_set_optimization_level(win->vk_shaderc_opts, shaderc_optimization_level_performance);
        }
    }
    VkShaderModule vs2 = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVs2D, shaderc_glsl_vertex_shader);
    VkShaderModule vs3 = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVs3D, shaderc_glsl_vertex_shader);
    VkShaderModule vs3i = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVs3DInst, shaderc_glsl_vertex_shader);
    VkShaderModule vssh = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVsShadow, shaderc_glsl_vertex_shader);
    VkShaderModule vsshi = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVsShadowInst, shaderc_glsl_vertex_shader);
    VkShaderModule vssky = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVsSkybox, shaderc_glsl_vertex_shader);
    VkShaderModule fs = vk_compile_glsl(win, win->vk_shaderc, kFletchVkFs, shaderc_glsl_fragment_shader);
    VkShaderModule fs3 = vk_compile_glsl(win, win->vk_shaderc, kFletchVkFs3D, shaderc_glsl_fragment_shader);
    VkShaderModule fs3_opaque = VK_NULL_HANDLE;
    {
        const char *ver_prefix = "#version 450\n";
        const char *opq_prefix = "#version 450\n#define FLETCH_OPAQUE_3D 1\n";
        size_t ver_len = strlen(ver_prefix);
        if (strncmp(kFletchVkFs3D, ver_prefix, ver_len) == 0) {
            const char *body = kFletchVkFs3D + ver_len;
            size_t opq_len = strlen(opq_prefix) + strlen(body) + 1u;
            char *opq_src = malloc(opq_len);
            if (opq_src != NULL) {
                memcpy(opq_src, opq_prefix, strlen(opq_prefix));
                strcpy(opq_src + strlen(opq_prefix), body);
                fs3_opaque = vk_compile_glsl(win, win->vk_shaderc, opq_src, shaderc_glsl_fragment_shader);
                free(opq_src);
            }
        }
    }
    VkShaderModule fssky = vk_compile_glsl(win, win->vk_shaderc, kFletchVkFsSkybox, shaderc_glsl_fragment_shader);
    win->vk_sh_vs = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVsFsq, shaderc_glsl_vertex_shader);
    win->vk_sh_quad_vs = vk_compile_glsl(win, win->vk_shaderc, kFletchVkShQuadVs, shaderc_glsl_vertex_shader);
    if (vs2 == VK_NULL_HANDLE || vs3 == VK_NULL_HANDLE || vs3i == VK_NULL_HANDLE ||
        vssh == VK_NULL_HANDLE || vsshi == VK_NULL_HANDLE || vssky == VK_NULL_HANDLE ||
        fs == VK_NULL_HANDLE || fs3 == VK_NULL_HANDLE || fs3_opaque == VK_NULL_HANDLE || fssky == VK_NULL_HANDLE ||
        win->vk_sh_vs == VK_NULL_HANDLE || win->vk_sh_quad_vs == VK_NULL_HANDLE) {
        if (vs2 != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vs2, NULL);
        if (vs3 != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vs3, NULL);
        if (vs3i != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vs3i, NULL);
        if (vssh != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vssh, NULL);
        if (vsshi != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vsshi, NULL);
        if (vssky != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vssky, NULL);
        if (fs != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, fs, NULL);
        if (fs3 != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, fs3, NULL);
        if (fs3_opaque != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, fs3_opaque, NULL);
        if (fssky != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, fssky, NULL);
        goto fail;
    }
    for (uint32_t i = 0u; i < 4u; i++) {
        win->vk_pipe2d[i] = vk_create_pipeline(win, vs2, fs, 0, i);
        win->vk_pipe3d[i] = vk_create_pipeline(win, vs3, fs3, 1, i);
        win->vk_pipe3d_inst[i] = vk_create_pipeline(win, vs3i, fs3, 1, i);
        if (win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
            win->vk_pipe2d_msaa[i] = vk_create_pipeline_ex(win, vs2, fs, 0, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout, win->vk_rp_msaa_load, VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS, VK_CULL_MODE_NONE);
            win->vk_pipe3d_msaa[i] = vk_create_pipeline_ex(win, vs3, fs3, 1, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            win->vk_pipe3d_inst_msaa[i] = vk_create_pipeline_ex(win, vs3i, fs3, 1, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
        }
    }
    win->vk_pipe_sky = vk_create_pipeline_ex(win, vssky, fssky, 0, 1, 1, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_load, VK_TRUE, VK_FALSE, VK_COMPARE_OP_LESS_OR_EQUAL, VK_CULL_MODE_NONE);
    if (win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
        win->vk_pipe_sky_msaa = vk_create_pipeline_ex(win, vssky, fssky, 0, 1, 1, 0u, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_msaa_load, VK_TRUE, VK_FALSE, VK_COMPARE_OP_LESS_OR_EQUAL, VK_CULL_MODE_NONE);
    }
    if (win->vk_hdr_ok && win->vk_rp_hdr_load != VK_NULL_HANDLE) {
        for (uint32_t i = 0u; i < 4u; i++) {
            win->vk_pipe2d_hdr[i] = vk_create_pipeline_ex(win, vs2, fs, 0, 0, 1, i, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout, win->vk_rp_hdr_load, VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS, VK_CULL_MODE_NONE);
            win->vk_pipe3d_hdr[i] = vk_create_pipeline_ex(win, vs3, fs3, 1, 0, 1, i, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_hdr_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            win->vk_pipe3d_inst_hdr[i] = vk_create_pipeline_ex(win, vs3i, fs3, 1, 0, 1, i, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_hdr_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            if (win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) {
                win->vk_pipe2d_msaa_hdr[i] = vk_create_pipeline_ex(win, vs2, fs, 0, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout, win->vk_rp_hdr_msaa_load, VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS, VK_CULL_MODE_NONE);
                win->vk_pipe3d_msaa_hdr[i] = vk_create_pipeline_ex(win, vs3, fs3, 1, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_hdr_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
                win->vk_pipe3d_inst_msaa_hdr[i] = vk_create_pipeline_ex(win, vs3i, fs3, 1, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_hdr_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            }
        }
        win->vk_pipe_sky_hdr = vk_create_pipeline_ex(win, vssky, fssky, 0, 1, 1, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_hdr_load, VK_TRUE, VK_FALSE, VK_COMPARE_OP_LESS_OR_EQUAL, VK_CULL_MODE_NONE);
        if (win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) {
            win->vk_pipe_sky_msaa_hdr = vk_create_pipeline_ex(win, vssky, fssky, 0, 1, 1, 0u, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_hdr_msaa_load, VK_TRUE, VK_FALSE, VK_COMPARE_OP_LESS_OR_EQUAL, VK_CULL_MODE_NONE);
        }
        int hdr_pipes_ok = (win->vk_pipe_sky_hdr != VK_NULL_HANDLE);
        for (uint32_t i = 0u; i < 4u; i++) {
            if (win->vk_pipe2d_hdr[i] == VK_NULL_HANDLE || win->vk_pipe3d_hdr[i] == VK_NULL_HANDLE || win->vk_pipe3d_inst_hdr[i] == VK_NULL_HANDLE) hdr_pipes_ok = 0;
        }
        if (!hdr_pipes_ok) {
            for (uint32_t i = 0u; i < 4u; i++) {
                if (win->vk_pipe2d_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_hdr[i], NULL); win->vk_pipe2d_hdr[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_hdr[i], NULL); win->vk_pipe3d_hdr[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_inst_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_hdr[i], NULL); win->vk_pipe3d_inst_hdr[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_skin_inst_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_skin_inst_hdr[i], NULL); win->vk_pipe3d_skin_inst_hdr[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe2d_msaa_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_msaa_hdr[i], NULL); win->vk_pipe2d_msaa_hdr[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_msaa_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_msaa_hdr[i], NULL); win->vk_pipe3d_msaa_hdr[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_inst_msaa_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_msaa_hdr[i], NULL); win->vk_pipe3d_inst_msaa_hdr[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_skin_inst_msaa_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_skin_inst_msaa_hdr[i], NULL); win->vk_pipe3d_skin_inst_msaa_hdr[i] = VK_NULL_HANDLE; }
            }
            if (win->vk_pipe_sky_hdr != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_hdr, NULL); win->vk_pipe_sky_hdr = VK_NULL_HANDLE; }
            if (win->vk_pipe_sky_msaa_hdr != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_msaa_hdr, NULL); win->vk_pipe_sky_msaa_hdr = VK_NULL_HANDLE; }
            win->vk_hdr_ok = 0;
        }
    }
    if (win->vk_depth_sampled_ok && win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
        win->vk_rp_depth_res = vk_create_depth_only_rp(win, win->vk_depth_fmt, 0);
    }
    if (win->vk_depth_sampled_ok && win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT && win->vk_rp_depth_res != VK_NULL_HANDLE) {
        VkDescriptorSetLayoutBinding dr_b = { .binding = 0u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT };
        VkDescriptorSetLayoutCreateInfo dr_dslci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1u, .pBindings = &dr_b };
        if (vkCreateDescriptorSetLayout(win->vk_dev, &dr_dslci, NULL, &win->vk_depth_res_dsl) == VK_SUCCESS) {
            VkPipelineLayoutCreateInfo dr_plci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1u, .pSetLayouts = &win->vk_depth_res_dsl };
            if (vkCreatePipelineLayout(win->vk_dev, &dr_plci, NULL, &win->vk_depth_res_layout) == VK_SUCCESS) {
                VkShaderModule fs_dr = vk_compile_glsl(win, win->vk_shaderc, kFletchVkFsDepthResolve, shaderc_glsl_fragment_shader);
                if (fs_dr != VK_NULL_HANDLE) {
                    win->vk_depth_res_pipe = vk_create_depth_resolve_pipe(win, fs_dr);
                    vkDestroyShaderModule(win->vk_dev, fs_dr, NULL);
                }
            }
        }
    }
    win->vk_pipe_shadow = vk_create_pipeline_ex(win, vssh, VK_NULL_HANDLE, 1, 0, 0, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_shadow_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
    win->vk_pipe_shadow_inst = vk_create_pipeline_ex(win, vsshi, VK_NULL_HANDLE, 1, 0, 0, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_shadow_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
    win->vk_pipe_shadow_skin_inst = VK_NULL_HANDLE;
    win->vk_vs2 = vs2; win->vk_fs2 = fs;
    win->vk_vs3 = vs3; win->vk_vs3i = vs3i; win->vk_vs3_skin_inst = VK_NULL_HANDLE; win->vk_fs3 = fs3; win->vk_fs3_opaque = fs3_opaque;
    vkDestroyShaderModule(win->vk_dev, vssh, NULL);
    vkDestroyShaderModule(win->vk_dev, vsshi, NULL);
    vkDestroyShaderModule(win->vk_dev, vssky, NULL);
    vkDestroyShaderModule(win->vk_dev, fssky, NULL);
    for (uint32_t i = 0u; i < 4u; i++) {
        if (win->vk_pipe2d[i] == VK_NULL_HANDLE || win->vk_pipe3d[i] == VK_NULL_HANDLE || win->vk_pipe3d_inst[i] == VK_NULL_HANDLE) goto fail;
    }
    if (win->vk_pipe_sky == VK_NULL_HANDLE || win->vk_pipe_shadow == VK_NULL_HANDLE || win->vk_pipe_shadow_inst == VK_NULL_HANDLE) goto fail;
    if (win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
        int msaa_ok = (win->vk_pipe_sky_msaa != VK_NULL_HANDLE);
        for (uint32_t i = 0u; i < 4u; i++) {
            if (win->vk_pipe2d_msaa[i] == VK_NULL_HANDLE || win->vk_pipe3d_msaa[i] == VK_NULL_HANDLE || win->vk_pipe3d_inst_msaa[i] == VK_NULL_HANDLE) msaa_ok = 0;
        }
        if (!msaa_ok) {
            for (uint32_t i = 0u; i < 4u; i++) {
                if (win->vk_pipe2d_msaa[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_msaa[i], NULL); win->vk_pipe2d_msaa[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_msaa[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_msaa[i], NULL); win->vk_pipe3d_msaa[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_inst_msaa[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_msaa[i], NULL); win->vk_pipe3d_inst_msaa[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_skin_inst_msaa[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_skin_inst_msaa[i], NULL); win->vk_pipe3d_skin_inst_msaa[i] = VK_NULL_HANDLE; }
            }
            if (win->vk_pipe_sky_msaa != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_msaa, NULL); win->vk_pipe_sky_msaa = VK_NULL_HANDLE; }
            if (win->vk_rp_msaa_clear != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_clear, NULL); win->vk_rp_msaa_clear = VK_NULL_HANDLE; }
            if (win->vk_rp_msaa_load != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_load, NULL); win->vk_rp_msaa_load = VK_NULL_HANDLE; }
            win->vk_msaa_max = VK_SAMPLE_COUNT_1_BIT;
        }
    }

    if (!vk_create_buffer(win, 512u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &win->vk_dummy_ubo, &win->vk_dummy_ubo_mem)) goto fail;
    {
        void *zptr = NULL;
        if (vkMapMemory(win->vk_dev, win->vk_dummy_ubo_mem, 0u, 512u, 0u, &zptr) != VK_SUCCESS || zptr == NULL) goto fail;
        memset(zptr, 0, 512u);
        vkUnmapMemory(win->vk_dev, win->vk_dummy_ubo_mem);
    }
    if (!vk_create_buffer(win, sizeof(FLETCH_VK_TYPE(Instance3D)), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &win->vk_dummy_inst_buf, &win->vk_dummy_inst_mem)) goto fail;
    if (!vk_create_buffer(win, 4096u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &win->vk_dummy_bones_buf, &win->vk_dummy_bones_mem)) goto fail;
    {
        float *bptr = NULL;
        if (vkMapMemory(win->vk_dev, win->vk_dummy_bones_mem, 0u, 4096u, 0u, (void **)&bptr) != VK_SUCCESS || bptr == NULL) goto fail;
        memset(bptr, 0, 4096u);
        for (size_t bi = 0u; bi < 64u; bi++) {
            bptr[bi * 16u + 0u] = 1.0f;
            bptr[bi * 16u + 5u] = 1.0f;
            bptr[bi * 16u + 10u] = 1.0f;
            bptr[bi * 16u + 15u] = 1.0f;
        }
        vkUnmapMemory(win->vk_dev, win->vk_dummy_bones_mem);
    }
    memset(&win->vk_env3d, 0, sizeof(win->vk_env3d));
    memset(&win->vk_ext3d, 0, sizeof(win->vk_ext3d));
    win->vk_ext3d.pbr_ext[2] = 0.2f;
    win->vk_ext3d.extra_meta[1] = 1.0f;
    win->vk_ext3d.fog_height[2] = 1.0f;
    win->vk_ext3d.sheen_color_rough[3] = 0.5f;
    if (!vk_create_image(win, 1u, 1u, VK_FORMAT_D32_SFLOAT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_ASPECT_DEPTH_BIT, &win->vk_dummy_shadow_img, &win->vk_dummy_shadow_mem, &win->vk_dummy_shadow_view)) goto fail;
    {
        VkFramebuffer dfb = VK_NULL_HANDLE;
        VkFramebufferCreateInfo dfbci = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = win->vk_rp_shadow_clear,
            .attachmentCount = 1u,
            .pAttachments = &win->vk_dummy_shadow_view,
            .width = 1u,
            .height = 1u,
            .layers = 1u,
        };
        if (vkCreateFramebuffer(win->vk_dev, &dfbci, NULL, &dfb) != VK_SUCCESS) goto fail;
        VkCommandBuffer init_cb = vk_begin_once(win);
        if (init_cb == VK_NULL_HANDLE) {
            vkDestroyFramebuffer(win->vk_dev, dfb, NULL);
            goto fail;
        }
        VkClearValue cv;
        cv.depthStencil.depth = 1.0f;
        cv.depthStencil.stencil = 0u;
        VkRenderPassBeginInfo drp = {
            .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
            .renderPass = win->vk_rp_shadow_clear,
            .framebuffer = dfb,
            .renderArea = { .offset = { 0, 0 }, .extent = { 1u, 1u } },
            .clearValueCount = 1u,
            .pClearValues = &cv,
        };
        vkCmdBeginRenderPass(init_cb, &drp, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdEndRenderPass(init_cb);
        vk_transition_image_ex(init_cb, win->vk_dummy_shadow_img, VK_IMAGE_ASPECT_DEPTH_BIT, 0u, 1u,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (vk_end_once(win, init_cb) <= 0) {
            vkDestroyFramebuffer(win->vk_dev, dfb, NULL);
            goto fail;
        }
        vkDestroyFramebuffer(win->vk_dev, dfb, NULL);
    }
    win->vk_bound_shadow_view = win->vk_dummy_shadow_view;

    VkDescriptorSetLayoutBinding sh_bindings[10] = {
        { .binding = 0u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 2u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 3u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 4u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 5u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 6u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 7u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 8u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 9u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
    };
    VkDescriptorSetLayoutCreateInfo sh_dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 10u,
        .pBindings = sh_bindings,
    };
    if (vkCreateDescriptorSetLayout(win->vk_dev, &sh_dslci, NULL, &win->vk_sh_dsl) != VK_SUCCESS) goto fail;
    VkPipelineLayoutCreateInfo sh_plci = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1u,
        .pSetLayouts = &win->vk_sh_dsl,
    };
    if (vkCreatePipelineLayout(win->vk_dev, &sh_plci, NULL, &win->vk_sh_layout) != VK_SUCCESS) goto fail;

    if (want_sc) {
        (void)vk_create_swapchain(win);
    }

    uint32_t phys_w = win->width * FLETCH_VK_WL_SCALE(win);
    uint32_t phys_h = win->height * FLETCH_VK_WL_SCALE(win);
    if (!vk_create_image(win, phys_w, phys_h, VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &win->vk_color_img, &win->vk_color_mem, &win->vk_color_view)) goto fail;
    if (!vk_create_image(win, phys_w, phys_h, win->vk_depth_fmt,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            vk_depth_barrier_aspect(win), &win->vk_depth_img, &win->vk_depth_mem, &win->vk_depth_view)) goto fail;
    win->vk_fb = vk_create_fb(win, win->vk_color_view, win->vk_depth_view, phys_w, phys_h);
    if (win->vk_fb == VK_NULL_HANDLE) goto fail;
    win->vk_color_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    win->vk_color_w = phys_w;
    win->vk_color_h = phys_h;

    win->vk_white.width = 1u;
    win->vk_white.height = 1u;
    if (!vk_create_image(win, 1u, 1u, VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &win->vk_white.image, &win->vk_white.alloc.mem, &win->vk_white.view)) goto fail;
    win->vk_white.layout = VK_IMAGE_LAYOUT_UNDEFINED;
    uint8_t white_px[4] = { 255u, 255u, 255u, 255u };
    if (!vk_upload_tex_region(win, &win->vk_white, 0u, 0u, 1u, 1u, white_px, 4u)) goto fail;
    if (!vk_alloc_tex_desc(win, &win->vk_white)) goto fail;
    win->vk_white.alive = 1u;

    win->vk_ready = 1;
    win->pending_clear = 1;
    return 1;

fail:
    vk_destroy_renderer(win);
    return 0;
}

static VkDescriptorSet vk_lookup_desc(FLETCH_VK_WIN *win, uint32_t slot, uint32_t gen) {
    if (gen == 0u || slot >= win->vk_tex_len) return win->vk_white.desc;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->desc == VK_NULL_HANDLE) return win->vk_white.desc;
    return s->desc;
}

static uint32_t vk_active_msaa(FLETCH_VK_WIN *win) {
    if (win->vk_rt_depth > 0) {
        int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
        if (rt_i >= 0 && (size_t)rt_i < win->vk_rt_len && win->vk_rt[rt_i].msaa_samples > 1u) {
            return win->vk_rt[rt_i].msaa_samples;
        }
    }
    return 1u;
}

static int vk_bytes_contains(const uint8_t *hay, size_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    if (hay == NULL || nlen == 0u || hay_len < nlen) return 0;
    for (size_t i = 0u; i + nlen <= hay_len; i++) {
        if (hay[i] == (uint8_t)needle[0] && memcmp(hay + i, needle, nlen) == 0) return 1;
    }
    return 0;
}

static int vk_resolve_tang_buf(
    FLETCH_VK_WIN *win,
    size_t vert_count,
    int use_static,
    VkBuffer static_tb,
    uint32_t static_tang_count,
    VkBuffer *out_buf,
    VkDeviceSize *out_off
) {
    if (vert_count == 0u) return 0;
    if (use_static && static_tb != VK_NULL_HANDLE && (size_t)static_tang_count >= vert_count) {
        *out_buf = static_tb;
        *out_off = 0u;
        return 1;
    }
    if (!use_static && win->vk_pending_tangs != NULL && win->vk_pending_tang_count >= vert_count &&
        vert_count <= SIZE_MAX / (4u * sizeof(float))) {
        size_t tbytes = vert_count * 4u * sizeof(float);
        void *tptr = NULL;
        if (vk_arena_alloc(win, (VkDeviceSize)tbytes, 16u, out_buf, out_off, &tptr)) {
            memcpy(tptr, win->vk_pending_tangs, tbytes);
            return 1;
        }
    }
    if (win->vk_fb_tb != VK_NULL_HANDLE && win->vk_fb_tb_count >= vert_count) {
        *out_buf = win->vk_fb_tb;
        *out_off = 0u;
        return 1;
    }
    size_t nc = vert_count < 64u ? 64u : vert_count;
    if (nc > SIZE_MAX / (4u * sizeof(float))) return 0;
    size_t nbytes = nc * 4u * sizeof(float);
    VkBuffer nb = VK_NULL_HANDLE;
    VkDeviceMemory nm = VK_NULL_HANDLE;
    if (!vk_create_buffer(win, (VkDeviceSize)nbytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &nb, &nm)) {
        return 0;
    }
    void *np = NULL;
    if (vkMapMemory(win->vk_dev, nm, 0u, (VkDeviceSize)nbytes, 0u, &np) != VK_SUCCESS || np == NULL) {
        vkDestroyBuffer(win->vk_dev, nb, NULL);
        vkFreeMemory(win->vk_dev, nm, NULL);
        return 0;
    }
    float *p = (float *)np;
    for (size_t i = 0u; i < nc; i++) {
        p[i * 4u + 0u] = 1.0f; p[i * 4u + 1u] = 0.0f; p[i * 4u + 2u] = 0.0f; p[i * 4u + 3u] = 1.0f;
    }
    if (win->vk_fb_tb != VK_NULL_HANDLE) {
        if (win->vk_fb_tb_ptr != NULL) vkUnmapMemory(win->vk_dev, win->vk_fb_tb_mem);
        if (vk_ensure_frame_cb(win) != VK_NULL_HANDLE) {
            vk_retire_buf(win, &win->vk_frames[win->vk_frame_idx], win->vk_fb_tb, win->vk_fb_tb_mem);
        } else {
            (void)vkDeviceWaitIdle(win->vk_dev);
            vkDestroyBuffer(win->vk_dev, win->vk_fb_tb, NULL);
            vkFreeMemory(win->vk_dev, win->vk_fb_tb_mem, NULL);
        }
    }
    win->vk_fb_tb = nb;
    win->vk_fb_tb_mem = nm;
    win->vk_fb_tb_ptr = np;
    win->vk_fb_tb_cap = (VkDeviceSize)nbytes;
    win->vk_fb_tb_count = nc;
    *out_buf = win->vk_fb_tb;
    *out_off = 0u;
    return 1;
}

static int vk_get_cached_env_desc(
    FLETCH_VK_WIN *win,
    VkImageView sh_view,
    VkImageView nm_v, VkSampler nm_s,
    VkImageView mr_v, VkSampler mr_s,
    VkImageView em_v, VkSampler em_s,
    const VkImageView av_hi[5], const VkSampler as_hi[5],
    VkImageView sd_v,
    VkImageView env_bv,
    VkDescriptorSet *out_ds
) {
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    FletchVkS1CacheKey key;
    memset(&key, 0, sizeof(key));
    key.views[0] = sh_view;
    key.views[1] = nm_v; key.samps[0] = nm_s;
    key.views[2] = mr_v; key.samps[1] = mr_s;
    key.views[3] = em_v; key.samps[2] = em_s;
    for (uint32_t k = 0u; k < 5u; k++) {
        key.views[4u + k] = av_hi[k];
        key.samps[3u + k] = as_hi[k];
    }
    key.views[9] = sd_v;
    key.views[10] = env_bv;
    uint64_t kh = 0xcbf29ce484222325ULL;
    const uint64_t *kw = (const uint64_t *)&key;
    for (size_t wi = 0u; wi < sizeof(key) / 8u; wi++) kh = vk_hash_mix64(kh, kw[wi]);
    if (f->s1_cache_cap == 0u || (f->s1_cache_len + 1u) * 10u >= f->s1_cache_cap * 7u) {
        size_t nc = f->s1_cache_cap == 0u ? 32u : f->s1_cache_cap * 2u;
        FletchVkS1CacheEntry *nt = calloc(nc, sizeof(FletchVkS1CacheEntry));
        if (nt == NULL) return 0;
        size_t mask = nc - 1u;
        for (size_t i = 0u; i < f->s1_cache_cap; i++) {
            if (f->s1_cache[i].used) {
                size_t idx = (size_t)f->s1_cache[i].hash & mask;
                while (nt[idx].used) idx = (idx + 1u) & mask;
                nt[idx] = f->s1_cache[i];
            }
        }
        free(f->s1_cache);
        f->s1_cache = nt;
        f->s1_cache_cap = nc;
    }
    size_t mask = f->s1_cache_cap - 1u;
    size_t idx = (size_t)kh & mask;
    while (f->s1_cache[idx].used) {
        if (f->s1_cache[idx].hash == kh && memcmp(&f->s1_cache[idx].key, &key, sizeof(key)) == 0) {
            *out_ds = f->s1_cache[idx].ds;
            return 1;
        }
        idx = (idx + 1u) & mask;
    }
    if (!vk_alloc_frame_desc(win, win->vk_env_dsl, out_ds)) return 0;
    VkDescriptorBufferInfo b_env = { .buffer = f->arena_buf, .offset = 0u, .range = sizeof(FLETCH_VK_TYPE(EnvShadowUniforms)) };
    VkDescriptorImageInfo i_sh = { .sampler = win->vk_shadow_sampler, .imageView = sh_view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorBufferInfo b_inst = { .buffer = f->inst_buf, .offset = 0u, .range = f->inst_window };
    VkDescriptorBufferInfo b_sky = { .buffer = f->arena_buf, .offset = 0u, .range = 1024u };
    VkDescriptorBufferInfo b_ext = { .buffer = f->arena_buf, .offset = 0u, .range = sizeof(FLETCH_VK_TYPE(Ext3DUniforms)) };
    VkDescriptorImageInfo i_nm = { .sampler = nm_s, .imageView = nm_v, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo i_mr = { .sampler = mr_s, .imageView = mr_v, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo i_em = { .sampler = em_s, .imageView = em_v, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo i_sd = { .sampler = win->vk_shadow_sampler, .imageView = sd_v, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo i_env = { .sampler = win->vk_env_sampler, .imageView = env_bv, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorBufferInfo b_bones = { .buffer = f->arena_buf, .offset = 0u, .range = 4096u };
    VkDescriptorImageInfo i_hi[5];
    for (uint32_t k = 0u; k < 5u; k++) {
        i_hi[k] = (VkDescriptorImageInfo){ .sampler = as_hi[k], .imageView = av_hi[k], .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    }
    VkWriteDescriptorSet w[16] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .pBufferInfo = &b_env },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_sh },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, .pBufferInfo = &b_inst },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .pBufferInfo = &b_sky },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_nm },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 5u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_mr },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 6u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_em },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 7u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .pBufferInfo = &b_ext },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 8u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_hi[0] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 9u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_sd },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 10u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_hi[1] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 11u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_hi[2] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 12u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_hi[3] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 13u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_hi[4] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 14u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &i_env },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 15u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .pBufferInfo = &b_bones },
    };
    vkUpdateDescriptorSets(win->vk_dev, 16u, w, 0u, NULL);
    f->s1_cache[idx].hash = kh;
    f->s1_cache[idx].used = 1u;
    f->s1_cache[idx].key = key;
    f->s1_cache[idx].ds = *out_ds;
    f->s1_cache_len += 1u;
    return 1;
}

static int vk_get_cached_set0_desc(
    FLETCH_VK_WIN *win,
    VkImageView tex_view, VkSampler tex_samp,
    VkDescriptorSet *out_ds
) {
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    uint64_t kh = vk_hash_mix64(vk_hash_mix64(0xcbf29ce484222325ULL, (uint64_t)(uintptr_t)tex_view), (uint64_t)(uintptr_t)tex_samp);
    if (f->s0_cache_cap == 0u || (f->s0_cache_len + 1u) * 10u >= f->s0_cache_cap * 7u) {
        size_t nc = f->s0_cache_cap == 0u ? 64u : f->s0_cache_cap * 2u;
        FletchVkS0CacheEntry *nt = calloc(nc, sizeof(FletchVkS0CacheEntry));
        if (nt == NULL) return 0;
        size_t mask = nc - 1u;
        for (size_t i = 0u; i < f->s0_cache_cap; i++) {
            if (f->s0_cache[i].ds != VK_NULL_HANDLE) {
                uint64_t eh = vk_hash_mix64(vk_hash_mix64(0xcbf29ce484222325ULL, (uint64_t)(uintptr_t)f->s0_cache[i].view), (uint64_t)(uintptr_t)f->s0_cache[i].samp);
                size_t idx = (size_t)eh & mask;
                while (nt[idx].ds != VK_NULL_HANDLE) idx = (idx + 1u) & mask;
                nt[idx] = f->s0_cache[i];
            }
        }
        free(f->s0_cache);
        f->s0_cache = nt;
        f->s0_cache_cap = nc;
    }
    size_t mask = f->s0_cache_cap - 1u;
    size_t idx = (size_t)kh & mask;
    while (f->s0_cache[idx].ds != VK_NULL_HANDLE) {
        if (f->s0_cache[idx].view == tex_view && f->s0_cache[idx].samp == tex_samp) {
            *out_ds = f->s0_cache[idx].ds;
            return 1;
        }
        idx = (idx + 1u) & mask;
    }
    if (!vk_alloc_frame_desc(win, win->vk_dsl, out_ds)) return 0;
    VkDescriptorBufferInfo dbi = { .buffer = f->arena_buf, .offset = 0u, .range = 512u };
    VkDescriptorImageInfo dii = { .sampler = tex_samp, .imageView = tex_view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkWriteDescriptorSet w[2] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .pBufferInfo = &dbi },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = *out_ds, .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &dii },
    };
    vkUpdateDescriptorSets(win->vk_dev, 2u, w, 0u, NULL);
    f->s0_cache[idx].view = tex_view;
    f->s0_cache[idx].samp = tex_samp;
    f->s0_cache[idx].ds = *out_ds;
    f->s0_cache_len += 1u;
    return 1;
}

static int vk_arena_upload_env(FLETCH_VK_WIN *win, const FLETCH_VK_TYPE(EnvShadowUniforms) *env, VkDeviceSize *out_off) {
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    if (f->env_cache_valid && memcmp(&f->env_cache_val, env, sizeof(*env)) == 0) {
        *out_off = f->env_cache_off;
        return 1;
    }
    VkBuffer buf = VK_NULL_HANDLE;
    void *ptr = NULL;
    if (!vk_arena_alloc(win, sizeof(*env), win->vk_ubo_align, &buf, out_off, &ptr)) return 0;
    memcpy(ptr, env, sizeof(*env));
    f->env_cache_val = *env;
    f->env_cache_off = *out_off;
    f->env_cache_valid = 1u;
    return 1;
}

static int vk_arena_upload_ext(FLETCH_VK_WIN *win, const FLETCH_VK_TYPE(Ext3DUniforms) *ext, VkDeviceSize *out_off) {
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    if (f->ext_cache_valid && memcmp(&f->ext_cache_val, ext, sizeof(*ext)) == 0) {
        *out_off = f->ext_cache_off;
        return 1;
    }
    VkBuffer buf = VK_NULL_HANDLE;
    void *ptr = NULL;
    if (!vk_arena_alloc(win, sizeof(*ext), win->vk_ubo_align, &buf, out_off, &ptr)) return 0;
    memcpy(ptr, ext, sizeof(*ext));
    f->ext_cache_val = *ext;
    f->ext_cache_off = *out_off;
    f->ext_cache_valid = 1u;
    return 1;
}

static int vk_arena_upload_c3d_params(FLETCH_VK_WIN *win, const uint8_t params[1024], VkDeviceSize *out_off) {
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    if (f->c3d_params_valid && memcmp(f->c3d_params_val, params, 1024u) == 0) {
        *out_off = f->c3d_params_off;
        return 1;
    }
    VkBuffer buf = VK_NULL_HANDLE;
    void *ptr = NULL;
    if (!vk_arena_alloc(win, 1024u, win->vk_ubo_align, &buf, out_off, &ptr)) return 0;
    memcpy(ptr, params, 1024u);
    memcpy(f->c3d_params_val, params, 1024u);
    f->c3d_params_off = *out_off;
    f->c3d_params_valid = 1u;
    return 1;
}

static inline FLETCH_VK_TYPE(Vertex2D) vk_apply_cam2d(const FLETCH_VK_WIN *win, FLETCH_VK_TYPE(Vertex2D) v) {
    float dx = (v.px - win->cam2d_tx) * win->cam2d_zoom;
    float dy = (v.py - win->cam2d_ty) * win->cam2d_zoom;
    v.px = dx * win->cam2d_cos - dy * win->cam2d_sin + win->cam2d_ox;
    v.py = dx * win->cam2d_sin + dy * win->cam2d_cos + win->cam2d_oy;
    return v;
}

static inline int vk_append_staged_2d_cmd(FLETCH_VK_WIN *win, uint32_t tex_slot, uint32_t tex_gen, uint32_t added_indices) {
    if (added_indices == 0u) return 1;
    if (win->staged_2d_cmd_len > 0u) {
        FLETCH_VK_TYPE(DrawCmd) *last = &win->staged_2d_cmds[win->staged_2d_cmd_len - 1u];
        if (last->tex_slot == tex_slot && last->tex_gen == tex_gen) {
            last->index_count += added_indices;
            return 1;
        }
    }
    if (win->staged_2d_cmd_len >= win->staged_2d_cmd_cap) {
        size_t nc = (win->staged_2d_cmd_cap == 0u) ? 256u : win->staged_2d_cmd_cap * 2u;
        FLETCH_VK_TYPE(DrawCmd) *next = realloc(win->staged_2d_cmds, nc * sizeof(FLETCH_VK_TYPE(DrawCmd)));
        if (next == NULL) return 0;
        win->staged_2d_cmds = next;
        win->staged_2d_cmd_cap = nc;
    }
    FLETCH_VK_TYPE(DrawCmd) cmd = {
        .first_index = win->staged_2d_icount,
        .index_count = added_indices,
        .tex_slot = tex_slot,
        .tex_gen = tex_gen,
    };
    win->staged_2d_cmds[win->staged_2d_cmd_len++] = cmd;
    return 1;
}

static int vk_flush_2d_internal(FLETCH_VK_WIN *win) {
    if (win->staged_2d_icount == 0u || win->staged_2d_cmd_len == 0u) return 1;
    if (win->vk_lost) {
        FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
        if (win->vk_frame_recording) { f->vb2d_off = win->staged_2d_vstart; f->ib2d_off = win->staged_2d_istart; }
        win->staged_2d_vcount = 0u; win->staged_2d_icount = 0u; win->staged_2d_cmd_len = 0u;
        return 0;
    }
    if (!win->vk_ready) {
        FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
        if (win->vk_frame_recording) { f->vb2d_off = win->staged_2d_vstart; f->ib2d_off = win->staged_2d_istart; }
        win->staged_2d_vcount = 0u; win->staged_2d_icount = 0u; win->staged_2d_cmd_len = 0u;
        return 1;
    }
    VkImage img = VK_NULL_HANDLE;
    VkImageLayout *layout = NULL;
    VkFramebuffer fb = VK_NULL_HANDLE;
    uint32_t aw = 0u, ah = 0u;
    int32_t *pend_clear = NULL;
    uint8_t *clr = NULL;
    vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
    if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) {
        FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
        if (win->vk_frame_recording) { f->vb2d_off = win->staged_2d_vstart; f->ib2d_off = win->staged_2d_istart; }
        win->staged_2d_vcount = 0u; win->staged_2d_icount = 0u; win->staged_2d_cmd_len = 0u;
        return 0;
    }
    VkRect2D sc = { .offset = { 0, 0 }, .extent = { aw, ah } };
    int skip_draw = 0;
    if (win->scissor_enabled) {
        float sx_scale = (win->vk_rt_depth == 0 && win->width > 0u) ? ((float)aw / (float)win->width) : 1.0f;
        float sy_scale = (win->vk_rt_depth == 0 && win->height > 0u) ? ((float)ah / (float)win->height) : 1.0f;
        int64_t x0 = 0, y0 = 0, x1 = (int64_t)aw, y1 = (int64_t)ah;
        double dx0 = floor((double)win->scissor_x * (double)sx_scale);
        double dy0 = floor((double)win->scissor_y * (double)sy_scale);
        double dx1 = floor(((double)win->scissor_x + (double)win->scissor_w) * (double)sx_scale + 0.5);
        double dy1 = floor(((double)win->scissor_y + (double)win->scissor_h) * (double)sy_scale + 0.5);
        if (dx0 > (double)aw) x0 = (int64_t)aw;
        else if (dx0 > 0.0) x0 = (int64_t)dx0;
        if (dy0 > (double)ah) y0 = (int64_t)ah;
        else if (dy0 > 0.0) y0 = (int64_t)dy0;
        if (dx1 < 0.0) x1 = 0;
        else if (dx1 < (double)aw) x1 = (int64_t)dx1;
        if (dy1 < 0.0) y1 = 0;
        else if (dy1 < (double)ah) y1 = (int64_t)dy1;
        if (x1 <= x0 || y1 <= y0) skip_draw = 1;
        else {
            sc.offset.x = (int32_t)x0;
            sc.offset.y = (int32_t)y0;
            sc.extent.width = (uint32_t)(x1 - x0);
            sc.extent.height = (uint32_t)(y1 - y0);
        }
    }
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    if (skip_draw) {
        f->vb2d_off = win->staged_2d_vstart;
        f->ib2d_off = win->staged_2d_istart;
        win->staged_2d_vcount = 0u; win->staged_2d_icount = 0u; win->staged_2d_cmd_len = 0u;
        return 1;
    }
    uint32_t bm = win->blend_mode < 7u ? win->blend_mode : 0u;
    uint32_t sm = win->stencil_mode <= 4u ? win->stencil_mode : 0u;
    int is_msaa = (vk_active_msaa(win) > 1u);
    int is_hdr = vk_active_is_hdr(win);
    VkPipeline pipe = vk_get_2d_st_pipe(win, 0u, 0u, 0u, is_hdr, is_msaa, bm, sm);
    if (pipe == VK_NULL_HANDLE) {
        f->vb2d_off = win->staged_2d_vstart;
        f->ib2d_off = win->staged_2d_istart;
        win->staged_2d_vcount = 0u; win->staged_2d_icount = 0u; win->staged_2d_cmd_len = 0u;
        return 0;
    }
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) return 0;
    if (!vk_begin_color_rp(win, cb, img, layout, fb, aw, ah, pend_clear, clr, is_msaa, is_hdr)) return 0;
    vk_cmd_bind_pipe(win, cb, pipe, win->vk_pipe_layout);
    vk_cmd_set_stref(win, cb, win->stencil_ref);
    VkViewport vp = { .x = 0.0f, .y = 0.0f, .width = (float)aw, .height = (float)ah, .minDepth = 0.0f, .maxDepth = 1.0f };
    vk_cmd_set_vp(win, cb, vp);
    vk_cmd_set_sc(win, cb, sc);
    float pc[2] = {
        (win->vk_rt_depth == 0 && win->width > 0u) ? (float)win->width : (float)aw,
        (win->vk_rt_depth == 0 && win->height > 0u) ? (float)win->height : (float)ah
    };
    vk_cmd_push_pc(win, cb, win->vk_pipe_layout, pc);
    vk_cmd_bind_vb(win, cb, 0u, f->vb2d_buf, win->staged_2d_vstart);
    vk_cmd_bind_ib(win, cb, f->ib2d_buf, win->staged_2d_istart);
    const uint32_t zero_dyn = 0u;
    for (size_t i = 0u; i < win->staged_2d_cmd_len; i++) {
        FLETCH_VK_TYPE(DrawCmd) *cmd = &win->staged_2d_cmds[i];
        VkDescriptorSet ds = win->vk_white.desc;
        if (cmd->tex_gen != 0u && cmd->tex_slot < win->vk_tex_len) {
            FletchVkTexSlot *ts = &win->vk_tex[cmd->tex_slot];
            if (ts->alive && ts->gen == cmd->tex_gen && !ts->is_depth && ts->image != img && !vk_is_active_rt_tex(win, cmd->tex_slot, cmd->tex_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                ds = vk_lookup_desc(win, cmd->tex_slot, cmd->tex_gen);
            }
        }
        vk_cmd_bind_ds0(win, cb, win->vk_pipe_layout, ds, 1u, &zero_dyn);
        vkCmdDrawIndexed(cb, cmd->index_count, 1u, cmd->first_index, 0, 0u);
    }
    win->staged_2d_vstart = f->vb2d_off;
    win->staged_2d_istart = f->ib2d_off;
    win->staged_2d_vcount = 0u;
    win->staged_2d_icount = 0u;
    win->staged_2d_cmd_len = 0u;
    return 1;
}

static int vk_submit_common(
    FLETCH_VK_WIN *win,
    int is_3d,
    const void *verts,
    size_t vert_bytes,
    const uint32_t *indices,
    size_t index_count,
    const FLETCH_VK_TYPE(DrawCmd) *cmds,
    size_t cmd_count,
    const FLETCH_VK_TYPE(Instance3D) *instances,
    size_t instance_count,
    const FLETCH_VK_TYPE(Uniforms3D) *uniforms,
    VkBuffer static_vb,
    VkBuffer static_ib,
    VkBuffer static_tb,
    uint32_t static_tang_count,
    VkBuffer static_sb,
    uint32_t static_skin_count
) {
    if (!vk_flush_2d_internal(win)) { win->vk_pending_tang_count = 0u; win->vk_pending_skin_count = 0u; return 0; }
    int use_static = (static_vb != VK_NULL_HANDLE && static_ib != VK_NULL_HANDLE);
    size_t draw_verts = (is_3d && sizeof(FLETCH_VK_TYPE(Vertex3D)) > 0u) ? (vert_bytes / sizeof(FLETCH_VK_TYPE(Vertex3D))) : 0u;
    int req_skin = (is_3d && win->vk_pending_skin_count > 0u && use_static && instances != NULL && instance_count > 0u &&
                    static_sb != VK_NULL_HANDLE && (size_t)static_skin_count >= draw_verts);
    win->vk_pending_skin_count = 0u;
    if ((!use_static && index_count > SIZE_MAX / sizeof(uint32_t)) || (instances != NULL && instance_count > SIZE_MAX / sizeof(FLETCH_VK_TYPE(Instance3D)))) { win->vk_pending_tang_count = 0u; return 0; }
    size_t idx_bytes_est = use_static ? 0u : (index_count * sizeof(uint32_t));
    if (!use_static && (vert_bytes > SIZE_MAX - idx_bytes_est || vert_bytes + idx_bytes_est > SIZE_MAX - 128u)) { win->vk_pending_tang_count = 0u; return 0; }
    if (is_3d && !use_static && draw_verts > (SIZE_MAX - 64u) / 16u) { win->vk_pending_tang_count = 0u; return 0; }
    VkDeviceSize tang_est = (is_3d && !use_static) ? (VkDeviceSize)(draw_verts * 16u + 64u) : 0u;
    VkDeviceSize stream_est = use_static ? 0u : (VkDeviceSize)(vert_bytes + idx_bytes_est + 128u);
    if (stream_est > UINT64_MAX - tang_est || stream_est + tang_est > UINT64_MAX - 16384u) { win->vk_pending_tang_count = 0u; return 0; }
    if (!vk_arena_ensure_cap(win, stream_est + tang_est + 16384u)) {
        win->vk_pending_tang_count = 0u;
        return 0;
    }
    FletchVkFrame *fr = &win->vk_frames[win->vk_frame_idx];
    VkDeviceSize bone_off = 0u;
    if (req_skin) {
        VkBuffer bone_buf = VK_NULL_HANDLE;
        void *bp = NULL;
        if (!vk_arena_alloc(win, 4096u, win->vk_ubo_align, &bone_buf, &bone_off, &bp)) {
            win->vk_pending_tang_count = 0u;
            return 0;
        }
        memcpy(bp, win->vk_pending_skin_bones, 4096u);
    }
    if (is_3d && win->vk_shadow_active && win->vk_shadow_fb != VK_NULL_HANDLE) {
        if (vert_bytes == 0u || index_count == 0u) { win->vk_pending_tang_count = 0u; return 1; }
        VkBuffer vb = static_vb, ib = static_ib;
        VkDeviceSize vb_off = 0u, ib_off = 0u;
        if (!use_static) {
            size_t idx_bytes = index_count * sizeof(uint32_t);
            void *vp = NULL, *ip = NULL;
            if (!vk_arena_alloc(win, (VkDeviceSize)vert_bytes, 16u, &vb, &vb_off, &vp) ||
                !vk_arena_alloc(win, (VkDeviceSize)idx_bytes, 16u, &ib, &ib_off, &ip)) {
                win->vk_pending_tang_count = 0u;
                return 0;
            }
            memcpy(vp, verts, vert_bytes);
            memcpy(ip, indices, idx_bytes);
        }
        VkDeviceSize inst_off = 0u;
        int has_inst = 0;
        if (instances != NULL && instance_count > 0u) {
            size_t ibytes = instance_count * sizeof(FLETCH_VK_TYPE(Instance3D));
            if (!vk_inst_alloc(win, instances, (VkDeviceSize)ibytes, &inst_off)) {
                win->vk_pending_tang_count = 0u;
                return 0;
            }
            has_inst = 1;
        } else if (!vk_inst_ensure_buf(win, sizeof(FLETCH_VK_TYPE(Instance3D)))) {
            win->vk_pending_tang_count = 0u;
            return 0;
        }
        const FLETCH_VK_TYPE(EnvShadowUniforms) *senv = (win->vk_shadow_csm && win->vk_shadow_cascade) ? &win->vk_shadow_vp1 : &win->vk_env3d;
        VkDeviceSize env_off = 0u, sky_off = fr->arena_sky_zero_off, ext_off = 0u, ubo0_off = 0u;
        if (!vk_arena_upload_env(win, senv, &env_off) ||
            !vk_arena_upload_ext(win, &win->vk_ext3d, &ext_off)) {
            win->vk_pending_tang_count = 0u;
            return 0;
        }
        int use_c3d_sh = (win->vk_c3d_active && (size_t)win->vk_c3d_slot < win->vk_sh3d_len &&
            win->vk_shaders_3d[win->vk_c3d_slot].alive && win->vk_shaders_3d[win->vk_c3d_slot].gen == win->vk_c3d_gen &&
            win->vk_shaders_3d[win->vk_c3d_slot].vs_mod != VK_NULL_HANDLE);
        VkImageView av[8]; VkSampler as[8];
        for (uint32_t ai = 0u; ai < 8u; ai++) { av[ai] = win->vk_white.view; as[ai] = win->vk_samplers[0]; }
        if (use_c3d_sh) {
            VkBuffer ubo0_buf = VK_NULL_HANDLE;
            void *ubo0_ptr = NULL;
            if (!vk_arena_alloc(win, 512u, win->vk_ubo_align, &ubo0_buf, &ubo0_off, &ubo0_ptr) ||
                !vk_arena_upload_c3d_params(win, win->vk_c3d_params, &sky_off)) {
                win->vk_pending_tang_count = 0u;
                return 0;
            }
            FLETCH_VK_TYPE(Shader3DScene) sc_sh = win->vk_c3d_scene;
            memcpy(sc_sh.vp, senv->light_vp, sizeof(sc_sh.vp));
            memset(ubo0_ptr, 0, 512u);
            memcpy(ubo0_ptr, &sc_sh, sizeof(FLETCH_VK_TYPE(Shader3DScene)));
            for (uint32_t ai = 0u; ai < 8u; ai++) {
                if (win->vk_c3d_aux_gen[ai] != 0u && win->vk_c3d_aux_slot[ai] < win->vk_tex_len) {
                    FletchVkTexSlot *ts = &win->vk_tex[win->vk_c3d_aux_slot[ai]];
                    if (ts->alive && ts->gen == win->vk_c3d_aux_gen[ai] && !ts->is_depth && ts->view != VK_NULL_HANDLE &&
                        ts->image != win->vk_shadow_img && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                        av[ai] = ts->view; as[ai] = vk_tex_sampler(win, ts);
                    }
                }
            }
        }
        VkBuffer tb = VK_NULL_HANDLE;
        VkDeviceSize tb_off = 0u;
        int need_tang = (use_c3d_sh && win->vk_shaders_3d[win->vk_c3d_slot].uses_tangent);
        if (need_tang) {
            int tok = vk_resolve_tang_buf(win, draw_verts, use_static, static_tb, static_tang_count, &tb, &tb_off);
            win->vk_pending_tang_count = 0u;
            if (!tok) return 0;
        } else {
            win->vk_pending_tang_count = 0u;
        }
        VkDescriptorSet set0 = win->vk_white.desc;
        if (use_c3d_sh) {
            if (!vk_get_cached_set0_desc(win, win->vk_white.view, win->vk_samplers[0], &set0)) return 0;
        }
        VkImageView av_hi[5] = { av[3], av[4], av[5], av[6], av[7] };
        VkSampler as_hi[5] = { as[3], as[4], as[5], as[6], as[7] };
        VkDescriptorSet env_ds = VK_NULL_HANDLE;
        if (!vk_get_cached_env_desc(win, win->vk_dummy_shadow_view,
                av[0], as[0], av[1], as[1], av[2], as[2], av_hi, as_hi, win->vk_dummy_shadow_view, win->vk_white.view, &env_ds)) {
            return 0;
        }
        VkCommandBuffer cb = vk_ensure_frame_cb(win);
        if (cb == VK_NULL_HANDLE) return 0;
        VkPipeline skin_sh_pipe = VK_NULL_HANDLE;
        if (req_skin) {
            skin_sh_pipe = use_c3d_sh
                ? vk_ensure_c3d_skin_shadow_pipe(win, &win->vk_shaders_3d[win->vk_c3d_slot])
                : (vk_ensure_skin_shadow_pipe(win) ? win->vk_pipe_shadow_skin_inst : VK_NULL_HANDLE);
        }
        int use_skin_sh = (skin_sh_pipe != VK_NULL_HANDLE);
        VkPipeline sh_pipe = use_skin_sh
            ? skin_sh_pipe
            : (use_c3d_sh
                ? vk_ensure_c3d_shadow_pipe(win, &win->vk_shaders_3d[win->vk_c3d_slot], has_inst)
                : (has_inst ? win->vk_pipe_shadow_inst : win->vk_pipe_shadow));
        if (sh_pipe == VK_NULL_HANDLE) {
            win->vk_pending_tang_count = 0u;
            return 0;
        }
        uint32_t sw = win->vk_shadow_w ? win->vk_shadow_w : win->vk_shadow_size;
        uint32_t sh = win->vk_shadow_h ? win->vk_shadow_h : win->vk_shadow_size;
        int do_clear = (win->vk_shadow_pending_clear || win->vk_shadow_layout == VK_IMAGE_LAYOUT_UNDEFINED);
        if (do_clear || win->vk_rp_active_fb != win->vk_shadow_fb || !win->vk_rp_active_shadow) {
            vk_end_active_rp(win);
            if (!do_clear && win->vk_shadow_layout != VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
                vk_transition_image_ex(cb, win->vk_shadow_img, VK_IMAGE_ASPECT_DEPTH_BIT, 0u, 1u,
                    win->vk_shadow_layout, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
            }
            VkClearValue cv;
            cv.depthStencil.depth = 1.0f;
            cv.depthStencil.stencil = 0u;
            VkRenderPass srp = do_clear ? win->vk_rp_shadow_clear : win->vk_rp_shadow_load;
            VkRenderPassBeginInfo rpbi = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = srp,
                .framebuffer = win->vk_shadow_fb,
                .renderArea = { .offset = { 0, 0 }, .extent = { sw, sh } },
                .clearValueCount = do_clear ? 1u : 0u,
                .pClearValues = do_clear ? &cv : NULL,
            };
            vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
            win->vk_rp_active_fb = win->vk_shadow_fb;
            win->vk_rp_active_rp = srp;
            win->vk_rp_active_shadow = 1;
            win->vk_rp_active_w = sw;
            win->vk_rp_active_h = sh;
            vk_reset_rp_shadow(win);
            win->vk_shadow_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            win->vk_shadow_pending_clear = 0;
            win->vk_frame_has_cmds = 1;
        }
        vk_cmd_bind_pipe(win, cb, sh_pipe, win->vk_pipe_layout_3d);
        int32_t vx = (win->vk_shadow_csm && win->vk_shadow_cascade) ? (int32_t)win->vk_shadow_size : 0;
        VkViewport vp = { .x = (float)vx, .y = 0.0f, .width = (float)win->vk_shadow_size, .height = (float)win->vk_shadow_size, .minDepth = 0.0f, .maxDepth = 1.0f };
        VkRect2D sc = { .offset = { vx, 0 }, .extent = { win->vk_shadow_size, win->vk_shadow_size } };
        vk_cmd_set_vp(win, cb, vp);
        vk_cmd_set_sc(win, cb, sc);
        uint32_t d0 = (uint32_t)ubo0_off;
        uint32_t d1[5] = { (uint32_t)env_off, (uint32_t)inst_off, (uint32_t)sky_off, (uint32_t)ext_off, (uint32_t)bone_off };
        vk_cmd_bind_ds0(win, cb, win->vk_pipe_layout_3d, set0, 1u, &d0);
        vk_cmd_bind_ds1(win, cb, win->vk_pipe_layout_3d, env_ds, d1);
        vk_cmd_bind_vb(win, cb, 0u, vb, vb_off);
        if (need_tang) vk_cmd_bind_vb(win, cb, 1u, tb, tb_off);
        if (use_skin_sh) vk_cmd_bind_vb(win, cb, 2u, static_sb, 0u);
        vk_cmd_bind_ib(win, cb, ib, ib_off);
        uint32_t ic = has_inst ? (uint32_t)instance_count : 1u;
        for (size_t i = 0u; i < cmd_count; i++) {
            vkCmdDrawIndexed(cb, cmds[i].index_count, ic, cmds[i].first_index, 0, 0u);
        }
        return 1;
    }

    VkImage img = VK_NULL_HANDLE;
    VkImageLayout *layout = NULL;
    VkFramebuffer fb = VK_NULL_HANDLE;
    uint32_t aw = 0u, ah = 0u;
    int32_t *pend_clear = NULL;
    uint8_t *clr = NULL;
    vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
    if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) {
        if (is_3d) win->vk_pending_tang_count = 0u;
        return 0;
    }

    VkRect2D sc = { .offset = { .x = 0, .y = 0 }, .extent = { .width = aw, .height = ah } };
    if (win->scissor_enabled) {
        float sx_scale = (win->vk_rt_depth == 0 && win->width > 0u) ? ((float)aw / (float)win->width) : 1.0f;
        float sy_scale = (win->vk_rt_depth == 0 && win->height > 0u) ? ((float)ah / (float)win->height) : 1.0f;
        int64_t x0 = 0, y0 = 0, x1 = (int64_t)aw, y1 = (int64_t)ah;
        double dx0 = floor((double)win->scissor_x * (double)sx_scale);
        double dy0 = floor((double)win->scissor_y * (double)sy_scale);
        double dx1 = floor(((double)win->scissor_x + (double)win->scissor_w) * (double)sx_scale + 0.5);
        double dy1 = floor(((double)win->scissor_y + (double)win->scissor_h) * (double)sy_scale + 0.5);
        if (dx0 > (double)aw) x0 = (int64_t)aw;
        else if (dx0 > 0.0) x0 = (int64_t)dx0;
        if (dy0 > (double)ah) y0 = (int64_t)ah;
        else if (dy0 > 0.0) y0 = (int64_t)dy0;
        if (dx1 < 0.0) x1 = 0;
        else if (dx1 < (double)aw) x1 = (int64_t)dx1;
        if (dy1 < 0.0) y1 = 0;
        else if (dy1 < (double)ah) y1 = (int64_t)dy1;
        if (x1 <= x0 || y1 <= y0) {
            if (is_3d) win->vk_pending_tang_count = 0u;
            return 1;
        }
        sc.offset.x = (int32_t)x0;
        sc.offset.y = (int32_t)y0;
        sc.extent.width = (uint32_t)(x1 - x0);
        sc.extent.height = (uint32_t)(y1 - y0);
    }

    if (vert_bytes == 0u || index_count == 0u) {
        if (is_3d) win->vk_pending_tang_count = 0u;
        return 1;
    }

    VkBuffer vb = static_vb, ib = static_ib;
    VkDeviceSize vb_off = 0u, ib_off = 0u;
    if (!use_static) {
        size_t idx_bytes = index_count * sizeof(uint32_t);
        void *vp = NULL, *ip = NULL;
        if (!vk_arena_alloc(win, (VkDeviceSize)vert_bytes, 16u, &vb, &vb_off, &vp) ||
            !vk_arena_alloc(win, (VkDeviceSize)idx_bytes, 16u, &ib, &ib_off, &ip)) {
            if (is_3d) win->vk_pending_tang_count = 0u;
            return 0;
        }
        memcpy(vp, verts, vert_bytes);
        memcpy(ip, indices, idx_bytes);
    }

    VkDeviceSize inst_off = 0u;
    int has_inst = 0;
    if (is_3d && instances != NULL && instance_count > 0u) {
        size_t ibytes = instance_count * sizeof(FLETCH_VK_TYPE(Instance3D));
        if (!vk_inst_alloc(win, instances, (VkDeviceSize)ibytes, &inst_off)) {
            win->vk_pending_tang_count = 0u;
            return 0;
        }
        has_inst = 1;
    } else if (is_3d && !vk_inst_ensure_buf(win, sizeof(FLETCH_VK_TYPE(Instance3D)))) {
        win->vk_pending_tang_count = 0u;
        return 0;
    }

    int use_c3d = (is_3d && win->vk_c3d_active && (size_t)win->vk_c3d_slot < win->vk_sh3d_len &&
        win->vk_shaders_3d[win->vk_c3d_slot].alive && win->vk_shaders_3d[win->vk_c3d_slot].gen == win->vk_c3d_gen);
    VkPipeline pipe = VK_NULL_HANDLE;
    uint32_t bm = is_3d
        ? ((win->rs3d_blend_mode == 1u) ? 0u : (win->rs3d_blend_mode == 2u) ? 1u : (win->rs3d_blend_mode == 3u) ? 4u : (win->blend_mode < 7u ? win->blend_mode : 0u))
        : (win->blend_mode < 7u ? win->blend_mode : 0u);
    int is_msaa = (vk_active_msaa(win) > 1u);
    int is_hdr = vk_active_is_hdr(win);
    int use_skin = (req_skin && (use_c3d ? (win->vk_shaders_3d[win->vk_c3d_slot].vsi_skin_mod != VK_NULL_HANDLE) : vk_ensure_skin_vs(win)));
    if (is_3d) {
        if (bm >= 4u || win->rs3d_depth_test != 0u || win->rs3d_depth_no_write != 0u || win->rs3d_cull_mode != 0u) {
            pipe = vk_get_or_create_3d_pipe(win, use_c3d, win->vk_c3d_slot, win->vk_c3d_gen, bm, has_inst, is_hdr, is_msaa,
                win->rs3d_depth_test, win->rs3d_depth_no_write, win->rs3d_cull_mode, use_skin);
        } else if (use_c3d) {
            FletchVkShader3DSlot *cs = &win->vk_shaders_3d[win->vk_c3d_slot];
            if (use_skin) {
                pipe = vk_get_or_create_c3d_skin_pipe(win, cs, bm, is_hdr, is_msaa);
                if (pipe == VK_NULL_HANDLE) use_skin = 0;
            }
            if (pipe == VK_NULL_HANDLE) {
                pipe = vk_ensure_c3d_pipe(win, cs, bm, has_inst, is_hdr, is_msaa);
            }
        } else {
            if (use_skin) {
                pipe = vk_get_or_create_skin_3d_pipe(win, bm, is_hdr, is_msaa);
                if (pipe == VK_NULL_HANDLE) use_skin = 0;
            }
            if (pipe == VK_NULL_HANDLE) {
                if (has_inst) {
                    pipe = is_hdr ? (is_msaa ? win->vk_pipe3d_inst_msaa_hdr[bm] : win->vk_pipe3d_inst_hdr[bm])
                                  : (is_msaa ? win->vk_pipe3d_inst_msaa[bm] : win->vk_pipe3d_inst[bm]);
                } else {
                    pipe = is_hdr ? (is_msaa ? win->vk_pipe3d_msaa_hdr[bm] : win->vk_pipe3d_hdr[bm])
                                  : (is_msaa ? win->vk_pipe3d_msaa[bm] : win->vk_pipe3d[bm]);
                }
            }
        }
    } else {
        pipe = vk_get_2d_st_pipe(win, 0u, 0u, 0u, is_hdr, is_msaa, bm, win->stencil_mode);
    }
    if (pipe == VK_NULL_HANDLE) {
        if (is_3d) win->vk_pending_tang_count = 0u;
        return 0;
    }

    VkBuffer tb = VK_NULL_HANDLE;
    VkDeviceSize tb_off = 0u;
    int need_tang = (is_3d && use_c3d && win->vk_shaders_3d[win->vk_c3d_slot].uses_tangent);
    if (need_tang) {
        int tok = vk_resolve_tang_buf(win, draw_verts, use_static, static_tb, static_tang_count, &tb, &tb_off);
        win->vk_pending_tang_count = 0u;
        if (!tok) return 0;
    } else if (is_3d) {
        win->vk_pending_tang_count = 0u;
    }

    VkDescriptorSet env_ds = VK_NULL_HANDLE;
    VkDeviceSize ubo3d_off = 0u, env_off = 0u, sky_off = fr->arena_sky_zero_off, ext_off = 0u;
    if (is_3d && uniforms != NULL) {
        if (use_c3d && win->vk_c3d_depth_gen != 0u && win->vk_c3d_depth_slot < win->vk_tex_len) {
            vk_ensure_rt_depth_resolved(win, win->vk_c3d_depth_slot, win->vk_c3d_depth_gen);
        }
        VkBuffer ubo3d_buf = VK_NULL_HANDLE;
        void *ubo_ptr = NULL;
        if (!vk_arena_alloc(win, 512u, win->vk_ubo_align, &ubo3d_buf, &ubo3d_off, &ubo_ptr)) return 0;
        memset(ubo_ptr, 0, 512u);
        if (use_c3d) {
            FLETCH_VK_TYPE(Shader3DScene) sc_copy = win->vk_c3d_scene;
            sc_copy.env_params[0] = is_hdr ? 65504.0f : 1.0f;
            memcpy(ubo_ptr, &sc_copy, sizeof(FLETCH_VK_TYPE(Shader3DScene)));
            if (!vk_arena_upload_c3d_params(win, win->vk_c3d_params, &sky_off)) return 0;
        } else {
            FLETCH_VK_TYPE(Uniforms3D) u_copy = *uniforms;
            u_copy.l3_cone[3] = is_hdr ? 1.0f : 0.0f;
            memcpy(ubo_ptr, &u_copy, sizeof(FLETCH_VK_TYPE(Uniforms3D)));
        }
        FLETCH_VK_TYPE(EnvShadowUniforms) env_copy = win->vk_env3d;
        VkImageView env_bv = win->vk_white.view;
        if (win->env_map_gen != 0u && win->env_map_slot < win->vk_tex_len) {
            FletchVkTexSlot *ets = &win->vk_tex[win->env_map_slot];
            if (ets->alive && ets->gen == win->env_map_gen && !ets->is_depth && ets->view != VK_NULL_HANDLE && ets->image != img && !vk_is_active_rt_tex(win, win->env_map_slot, win->env_map_gen) && ets->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                if (use_c3d) {
                    env_copy.sky_zenith[3] = (env_copy.sky_zenith[3] > 0.5f) ? 2.0f : -1.0f;
                } else if (env_copy.sky_zenith[3] > 0.5f) {
                    env_copy.sky_zenith[3] = 2.0f;
                }
                env_bv = ets->view;
            }
        }
        FLETCH_VK_TYPE(Ext3DUniforms) ext_copy = win->vk_ext3d;
        ext_copy.extra_meta[2] = (float)aw;
        ext_copy.extra_meta[3] = (float)ah;
        if (!vk_arena_upload_env(win, &env_copy, &env_off) ||
            !vk_arena_upload_ext(win, &ext_copy, &ext_off)) {
            return 0;
        }

        int pbr_flags = (int)(uniforms->camera_pos[3] + 0.5f);
        VkImageView nm_v = win->vk_white.view, mr_v = win->vk_white.view, em_v = win->vk_white.view;
        VkSampler nm_s = win->vk_samplers[0], mr_s = win->vk_samplers[0], em_s = win->vk_samplers[0];
        VkImageView av_hi[5] = { win->vk_white.view, win->vk_white.view, win->vk_white.view, win->vk_white.view, win->vk_white.view };
        VkSampler as_hi[5] = { win->vk_samplers[0], win->vk_samplers[0], win->vk_samplers[0], win->vk_samplers[0], win->vk_samplers[0] };
        VkImageView sd_v = win->vk_dummy_shadow_view;
        if (use_c3d) {
            VkImageView *avs[8] = { &nm_v, &mr_v, &em_v, &av_hi[0], &av_hi[1], &av_hi[2], &av_hi[3], &av_hi[4] };
            VkSampler *ass[8] = { &nm_s, &mr_s, &em_s, &as_hi[0], &as_hi[1], &as_hi[2], &as_hi[3], &as_hi[4] };
            for (uint32_t ai = 0u; ai < 8u; ai++) {
                if (win->vk_c3d_aux_gen[ai] != 0u && win->vk_c3d_aux_slot[ai] < win->vk_tex_len) {
                    FletchVkTexSlot *ts = &win->vk_tex[win->vk_c3d_aux_slot[ai]];
                    if (ts->alive && ts->gen == win->vk_c3d_aux_gen[ai] && !ts->is_depth && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, win->vk_c3d_aux_slot[ai], win->vk_c3d_aux_gen[ai]) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                        *avs[ai] = ts->view; *ass[ai] = vk_tex_sampler(win, ts);
                    }
                }
            }
            if (win->vk_c3d_depth_gen != 0u && win->vk_c3d_depth_slot < win->vk_tex_len) {
                FletchVkTexSlot *ts = &win->vk_tex[win->vk_c3d_depth_slot];
                if (ts->alive && ts->gen == win->vk_c3d_depth_gen && ts->is_depth && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, win->vk_c3d_depth_slot, win->vk_c3d_depth_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                    sd_v = ts->view;
                }
            }
        } else {
            if ((pbr_flags & 1) != 0 && win->pbr_normal_gen != 0u && win->pbr_normal_slot < win->vk_tex_len) {
                FletchVkTexSlot *ts = &win->vk_tex[win->pbr_normal_slot];
                if (ts->alive && ts->gen == win->pbr_normal_gen && !ts->is_depth && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, win->pbr_normal_slot, win->pbr_normal_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                    nm_v = ts->view; nm_s = vk_tex_sampler(win, ts);
                }
            }
            if ((pbr_flags & 2) != 0 && win->pbr_mr_gen != 0u && win->pbr_mr_slot < win->vk_tex_len) {
                FletchVkTexSlot *ts = &win->vk_tex[win->pbr_mr_slot];
                if (ts->alive && ts->gen == win->pbr_mr_gen && !ts->is_depth && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, win->pbr_mr_slot, win->pbr_mr_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                    mr_v = ts->view; mr_s = vk_tex_sampler(win, ts);
                }
            }
            if ((pbr_flags & 4) != 0 && win->pbr_em_gen != 0u && win->pbr_em_slot < win->vk_tex_len) {
                FletchVkTexSlot *ts = &win->vk_tex[win->pbr_em_slot];
                if (ts->alive && ts->gen == win->pbr_em_gen && !ts->is_depth && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, win->pbr_em_slot, win->pbr_em_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                    em_v = ts->view; em_s = vk_tex_sampler(win, ts);
                }
            }
        }
        VkImageView sh_bv = (win->vk_bound_shadow_view != VK_NULL_HANDLE) ? win->vk_bound_shadow_view : win->vk_dummy_shadow_view;
        if (!vk_get_cached_env_desc(win, sh_bv,
                nm_v, nm_s, mr_v, mr_s, em_v, em_s, av_hi, as_hi, sd_v, env_bv, &env_ds)) {
            return 0;
        }
    }

    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) return 0;
    if (!vk_begin_color_rp(win, cb, img, layout, fb, aw, ah, pend_clear, clr, is_msaa, is_hdr)) return 0;
    VkPipelineLayout play = is_3d ? win->vk_pipe_layout_3d : win->vk_pipe_layout;
    vk_cmd_bind_pipe(win, cb, pipe, play);
    vk_cmd_set_stref(win, cb, win->stencil_ref);
    VkViewport vp = { .x = 0.0f, .y = 0.0f, .width = (float)aw, .height = (float)ah, .minDepth = 0.0f, .maxDepth = 1.0f };
    vk_cmd_set_vp(win, cb, vp);
    vk_cmd_set_sc(win, cb, sc);
    float pc[2] = {
        (win->vk_rt_depth == 0 && win->width > 0u) ? (float)win->width : (float)aw,
        (win->vk_rt_depth == 0 && win->height > 0u) ? (float)win->height : (float)ah
    };
    vk_cmd_push_pc(win, cb, play, pc);
    vk_cmd_bind_vb(win, cb, 0u, vb, vb_off);
    if (need_tang) vk_cmd_bind_vb(win, cb, 1u, tb, tb_off);
    if (use_skin) vk_cmd_bind_vb(win, cb, 2u, static_sb, 0u);
    vk_cmd_bind_ib(win, cb, ib, ib_off);
    if (is_3d && env_ds != VK_NULL_HANDLE) {
        uint32_t d1[5] = { (uint32_t)env_off, (uint32_t)inst_off, (uint32_t)sky_off, (uint32_t)ext_off, (uint32_t)bone_off };
        vk_cmd_bind_ds1(win, cb, play, env_ds, d1);
    }
    uint32_t ic = (is_3d && has_inst) ? (uint32_t)instance_count : 1u;
    uint32_t d0 = (is_3d && uniforms != NULL) ? (uint32_t)ubo3d_off : 0u;
    for (size_t i = 0u; i < cmd_count; i++) {
        VkDescriptorSet ds = win->vk_white.desc;
        if (is_3d && uniforms != NULL) {
            VkImageView tv = win->vk_white.view;
            VkSampler ts_s = win->vk_samplers[0];
            if (cmds[i].tex_gen != 0u && cmds[i].tex_slot < win->vk_tex_len) {
                FletchVkTexSlot *ts = &win->vk_tex[cmds[i].tex_slot];
                if (ts->alive && ts->gen == cmds[i].tex_gen && !ts->is_depth && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, cmds[i].tex_slot, cmds[i].tex_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                    tv = ts->view; ts_s = vk_tex_sampler(win, ts);
                }
            }
            if (!vk_get_cached_set0_desc(win, tv, ts_s, &ds)) return 0;
        } else if (cmds[i].tex_gen != 0u && cmds[i].tex_slot < win->vk_tex_len) {
            FletchVkTexSlot *ts = &win->vk_tex[cmds[i].tex_slot];
            if (ts->alive && ts->gen == cmds[i].tex_gen && !ts->is_depth && ts->image != img && !vk_is_active_rt_tex(win, cmds[i].tex_slot, cmds[i].tex_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                ds = vk_lookup_desc(win, cmds[i].tex_slot, cmds[i].tex_gen);
            }
        }
        vk_cmd_bind_ds0(win, cb, play, ds, 1u, &d0);
        vkCmdDrawIndexed(cb, cmds[i].index_count, ic, cmds[i].first_index, 0, 0u);
    }
    return 1;
}

#endif // FLETCH_HAVE_VK_RENDER
#endif // FLETCH_HAVE_VULKAN

static int32_t fletch_vk_validate_draw_cmds(
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FLETCH_VK_TYPE(DrawCmd) *cmds,
    size_t cmd_count
) {
    for (size_t i = 0u; i < cmd_count; i++) {
        size_t first = (size_t)cmds[i].first_index;
        size_t count = (size_t)cmds[i].index_count;
        if (first > index_count || count > index_count - first) return 0;
        for (size_t k = first; k < first + count; k++) {
            if ((size_t)indices[k] >= vert_count) return 0;
        }
    }
    return 1;
}

int32_t FLETCH_VK_FN(vk_is_active)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    return (win->vk_ready && !win->vk_lost) ? 1 : 0;
#else
    (void)handle;
    return 0;
#endif
}

static uint64_t FLETCH_VK_FN(tex_create_impl)(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len, int is_srgb) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || w == 0u || h == 0u || rgba == NULL) return 0u;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready) return 0u;
    uint64_t px = (uint64_t)w * (uint64_t)h;
    uint64_t max_px = (uint64_t)SIZE_MAX / 4u;
    if (px > max_px) return 0u;
    size_t need = (size_t)(px * 4u);
    if (len < need) return 0u;
    uint32_t slot = 0u;
    if (win->vk_tex_free_len > 0u) {
        slot = win->vk_tex_free[--win->vk_tex_free_len];
    } else {
        if (win->vk_tex_len == win->vk_tex_cap) {
            size_t nc = win->vk_tex_cap == 0u ? 16u : win->vk_tex_cap * 2u;
            FletchVkTexSlot *nt = realloc(win->vk_tex, nc * sizeof(FletchVkTexSlot));
            if (nt == NULL) return 0u;
            memset(nt + win->vk_tex_cap, 0, (nc - win->vk_tex_cap) * sizeof(FletchVkTexSlot));
            win->vk_tex = nt;
            win->vk_tex_cap = nc;
        }
        slot = (uint32_t)win->vk_tex_len++;
        win->vk_tex[slot].gen = 1u;
    }
    FletchVkTexSlot *s = &win->vk_tex[slot];
    s->width = w; s->height = h; s->mip_levels = 1u; s->filter = 0u; s->wrap = 0u; s->aniso = 0u;
    s->is_srgb = is_srgb ? 1u : 0u; s->rt_owned = 0u; s->is_depth = 0u; s->is_compressed = 0u;
    s->layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (!vk_create_image_suballoc(win, w, h, 1u, VK_SAMPLE_COUNT_1_BIT,
            is_srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &s->image, &s->alloc, &s->view)) {
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    if (!vk_alloc_tex_desc(win, s)) {
        vkDestroyImageView(win->vk_dev, s->view, NULL);
        vkDestroyImage(win->vk_dev, s->image, NULL);
        vk_free_alloc(win, s->alloc);
        s->view = VK_NULL_HANDLE; s->image = VK_NULL_HANDLE; memset(&s->alloc, 0, sizeof(s->alloc));
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    if (!vk_upload_tex_region(win, s, 0u, 0u, w, h, rgba, len)) {
        vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, 1u, &s->desc);
        vkDestroyImageView(win->vk_dev, s->view, NULL);
        vkDestroyImage(win->vk_dev, s->image, NULL);
        vk_free_alloc(win, s->alloc);
        s->desc = VK_NULL_HANDLE; s->view = VK_NULL_HANDLE; s->image = VK_NULL_HANDLE; memset(&s->alloc, 0, sizeof(s->alloc));
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    s->alive = 1u;
    return (uint64_t)slot | ((uint64_t)s->gen << 32u);
#else
    (void)handle; (void)w; (void)h; (void)rgba; (void)len; (void)is_srgb;
    return 0u;
#endif
}

uint64_t FLETCH_VK_FN(tex_create)(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
    return FLETCH_VK_FN(tex_create_impl)(handle, w, h, rgba, len, 0);
}

uint64_t FLETCH_VK_FN(tex_create_srgb)(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
    return FLETCH_VK_FN(tex_create_impl)(handle, w, h, rgba, len, 1);
}

#if FLETCH_HAVE_VK_RENDER
static VkFormat vk_compressed_fmt(uint32_t fmt) {
    switch (fmt) {
        case 0u: return VK_FORMAT_R8G8B8A8_UNORM;
        case 1u: return VK_FORMAT_R8G8B8A8_SRGB;
        case 2u: return VK_FORMAT_BC3_UNORM_BLOCK;
        case 3u: return VK_FORMAT_BC3_SRGB_BLOCK;
        case 4u: return VK_FORMAT_BC7_UNORM_BLOCK;
        case 5u: return VK_FORMAT_BC7_SRGB_BLOCK;
        case 6u: return VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
        case 7u: return VK_FORMAT_ASTC_4x4_SRGB_BLOCK;
        default: return VK_FORMAT_UNDEFINED;
    }
}
#endif

int32_t FLETCH_VK_FN(supports_compressed_texture)(uint64_t handle, uint32_t fmt) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || fmt > 7u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_phys == VK_NULL_HANDLE) return 0;
    if (fmt >= 2u && fmt <= 5u && !win->vk_bc_ok) return 0;
    if ((fmt == 6u || fmt == 7u) && !win->vk_astc_ok) return 0;
    VkFormat vf = vk_compressed_fmt(fmt);
    if (vf == VK_FORMAT_UNDEFINED) return 0;
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(win->vk_phys, vf, &fp);
    VkFormatFeatureFlags need = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT | (fmt < 2u ? VK_FORMAT_FEATURE_TRANSFER_SRC_BIT : 0u);
    return ((fp.optimalTilingFeatures & need) == need) ? 1 : 0;
#else
    (void)handle; (void)fmt;
    return 0;
#endif
}

uint64_t FLETCH_VK_FN(tex_create_compressed)(uint64_t handle, uint32_t w, uint32_t h, uint32_t fmt, uint32_t mip_count, const uint8_t *mip_bytes, size_t total_len, const uint64_t *mip_offsets, size_t offsets_len, const uint64_t *mip_sizes, size_t sizes_len) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || w == 0u || h == 0u || w > 16384u || h > 16384u || fmt > 7u) return 0u;
    if (mip_count == 0u || mip_count > 16u || mip_bytes == NULL || mip_offsets == NULL || mip_sizes == NULL) return 0u;
    uint32_t max_dim = w > h ? w : h;
    uint32_t max_mips = 1u;
    while (max_dim > 1u) { max_dim >>= 1u; max_mips += 1u; }
    if (mip_count > max_mips) return 0u;
    if (offsets_len < (size_t)mip_count || sizes_len < (size_t)mip_count) return 0u;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || !FLETCH_VK_FN(supports_compressed_texture)(handle, fmt)) return 0u;
    uint32_t is_blk = (fmt >= 2u && fmt <= 7u) ? 1u : 0u;
    if (is_blk && (((w & 3u) != 0u) || ((h & 3u) != 0u))) return 0u;
    VkFormat vf = vk_compressed_fmt(fmt);
    size_t stg_offsets[16];
    size_t need_sizes[16];
    size_t stg_total = 0u;
    size_t align_n = (size_t)vk_max_align(16u, win->vk_copy_align);
    for (uint32_t lv = 0u; lv < mip_count; lv++) {
        uint32_t mw = (w >> lv) > 0u ? (w >> lv) : 1u;
        uint32_t mh = (h >> lv) > 0u ? (h >> lv) : 1u;
        size_t need = is_blk ? (size_t)((mw + 3u) / 4u) * (size_t)((mh + 3u) / 4u) * 16u : (size_t)mw * (size_t)mh * 4u;
        uint64_t off = mip_offsets[lv];
        uint64_t sz = mip_sizes[lv];
        if (off > (uint64_t)total_len || sz > (uint64_t)total_len - off || sz < (uint64_t)need) return 0u;
        size_t aligned = (size_t)vk_align_up((VkDeviceSize)stg_total, (VkDeviceSize)align_n);
        if (aligned < stg_total || aligned > SIZE_MAX - need) return 0u;
        stg_offsets[lv] = aligned;
        need_sizes[lv] = need;
        stg_total = aligned + need;
    }
    VkBuffer stg_buf = VK_NULL_HANDLE;
    VkDeviceSize stg_base = 0u;
    void *stg_ptr = NULL;
    if (!vk_arena_alloc(win, (VkDeviceSize)stg_total, (VkDeviceSize)align_n, &stg_buf, &stg_base, &stg_ptr)) return 0u;
    for (uint32_t lv = 0u; lv < mip_count; lv++) {
        memcpy((uint8_t *)stg_ptr + stg_offsets[lv], mip_bytes + (size_t)mip_offsets[lv], need_sizes[lv]);
    }
    uint32_t slot = 0u;
    if (win->vk_tex_free_len > 0u) {
        slot = win->vk_tex_free[--win->vk_tex_free_len];
    } else {
        if (win->vk_tex_len == win->vk_tex_cap) {
            size_t nc = win->vk_tex_cap == 0u ? 16u : win->vk_tex_cap * 2u;
            FletchVkTexSlot *nt = realloc(win->vk_tex, nc * sizeof(FletchVkTexSlot));
            if (nt == NULL) return 0u;
            memset(nt + win->vk_tex_cap, 0, (nc - win->vk_tex_cap) * sizeof(FletchVkTexSlot));
            win->vk_tex = nt;
            win->vk_tex_cap = nc;
        }
        slot = (uint32_t)win->vk_tex_len++;
        win->vk_tex[slot].gen = 1u;
    }
    FletchVkTexSlot *s = &win->vk_tex[slot];
    s->width = w; s->height = h; s->mip_levels = mip_count; s->filter = 0u; s->wrap = 0u; s->aniso = 0u;
    s->is_srgb = (fmt == 1u || fmt == 3u || fmt == 5u || fmt == 7u) ? 1u : 0u;
    s->rt_owned = 0u; s->is_depth = 0u; s->is_compressed = (uint8_t)is_blk; s->layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (!vk_create_image_suballoc(win, w, h, mip_count, VK_SAMPLE_COUNT_1_BIT, vf,
            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | (is_blk ? 0u : VK_IMAGE_USAGE_TRANSFER_SRC_BIT),
            VK_IMAGE_ASPECT_COLOR_BIT, &s->image, &s->alloc, &s->view)) {
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    if (!vk_alloc_tex_desc(win, s)) {
        vkDestroyImageView(win->vk_dev, s->view, NULL); vkDestroyImage(win->vk_dev, s->image, NULL); vk_free_alloc(win, s->alloc);
        s->view = VK_NULL_HANDLE; s->image = VK_NULL_HANDLE; memset(&s->alloc, 0, sizeof(s->alloc));
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    vk_end_active_rp(win);
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) {
        vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, 1u, &s->desc);
        vkDestroyImageView(win->vk_dev, s->view, NULL); vkDestroyImage(win->vk_dev, s->image, NULL); vk_free_alloc(win, s->alloc);
        s->desc = VK_NULL_HANDLE; s->view = VK_NULL_HANDLE; s->image = VK_NULL_HANDLE; memset(&s->alloc, 0, sizeof(s->alloc));
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    vk_transition_image_ex(cb, s->image, VK_IMAGE_ASPECT_COLOR_BIT, 0u, mip_count, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    for (uint32_t lv = 0u; lv < mip_count; lv++) {
        uint32_t mw = (w >> lv) > 0u ? (w >> lv) : 1u;
        uint32_t mh = (h >> lv) > 0u ? (h >> lv) : 1u;
        VkBufferImageCopy reg = {
            .bufferOffset = stg_base + (VkDeviceSize)stg_offsets[lv],
            .imageSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = lv, .baseArrayLayer = 0u, .layerCount = 1u },
            .imageOffset = { .x = 0, .y = 0, .z = 0 },
            .imageExtent = { .width = mw, .height = mh, .depth = 1u },
        };
        vkCmdCopyBufferToImage(cb, stg_buf, s->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &reg);
    }
    vk_transition_image_ex(cb, s->image, VK_IMAGE_ASPECT_COLOR_BIT, 0u, mip_count, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    s->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    s->alive = 1u;
    win->vk_frame_has_cmds = 1;
    return (uint64_t)slot | ((uint64_t)s->gen << 32u);
#else
    (void)handle; (void)w; (void)h; (void)fmt; (void)mip_count; (void)mip_bytes; (void)total_len; (void)mip_offsets; (void)offsets_len; (void)mip_sizes; (void)sizes_len;
    return 0u;
#endif
}

int32_t FLETCH_VK_FN(tex_update)(uint64_t handle, uint32_t slot, uint32_t gen, const uint8_t *rgba, size_t len) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u || rgba == NULL) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return 0;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->rt_owned || s->is_depth || s->is_compressed) return 0;
    return vk_upload_tex_region(win, s, 0u, 0u, s->width, s->height, rgba, len);
#else
    (void)handle; (void)slot; (void)gen; (void)rgba; (void)len;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(tex_update_rec)(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u || rgba == NULL || w == 0u || h == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return 0;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->rt_owned || s->is_depth || s->is_compressed) return 0;
    return vk_upload_tex_region(win, s, x, y, w, h, rgba, len);
#else
    (void)handle; (void)slot; (void)gen; (void)x; (void)y; (void)w; (void)h; (void)rgba; (void)len;
    return 0;
#endif
}

void FLETCH_VK_FN(tex_set_filter)(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->is_depth) return;
    uint8_t nf = (uint8_t)(filter <= 2u ? filter : 1u);
    if (s->filter == nf) return;
    (void)vk_flush_2d_internal(win);
    uint8_t old_f = s->filter;
    s->filter = nf;
    if (!vk_replace_tex_desc_deferred(win, s)) {
        s->filter = old_f;
    }
#else
    (void)handle; (void)slot; (void)gen; (void)filter;
#endif
}

int32_t FLETCH_VK_FN(tex_gen_mipmaps)(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return 0;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->image == VK_NULL_HANDLE || s->rt_owned || s->is_depth) return 0;
    if (s->is_compressed) return (s->mip_levels > 1u) ? 1 : 0;
    if (s->width <= 1u && s->height <= 1u) return 1;
    uint32_t max_dim = s->width > s->height ? s->width : s->height;
    uint32_t mips = 1u;
    while (max_dim > 1u) { max_dim >>= 1u; mips += 1u; }
    if (s->mip_levels >= mips) return 1;
    if (win->vk_lost) return 0;
    VkFormat mip_fmt = s->is_srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
    VkFormatProperties fmt_props;
    memset(&fmt_props, 0, sizeof(fmt_props));
    vkGetPhysicalDeviceFormatProperties(win->vk_phys, mip_fmt, &fmt_props);
    VkFormatFeatureFlags need_feats = VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    if ((fmt_props.optimalTilingFeatures & need_feats) != need_feats) return 0;
    if (!vk_flush_2d_internal(win)) return 0;
    VkImage new_img = VK_NULL_HANDLE;
    FletchVkAlloc new_alloc;
    memset(&new_alloc, 0, sizeof(new_alloc));
    VkImageView new_view = VK_NULL_HANDLE;
    if (!vk_create_image_suballoc(win, s->width, s->height, mips, VK_SAMPLE_COUNT_1_BIT,
            mip_fmt,
            VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &new_img, &new_alloc, &new_view)) {
        return 0;
    }
    int use_frame_cb = win->vk_frame_recording ? 1 : 0;
    if (use_frame_cb) vk_end_active_rp(win);
    VkCommandBuffer cb = use_frame_cb ? win->vk_frames[win->vk_frame_idx].cb : vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) {
        vkDestroyImageView(win->vk_dev, new_view, NULL);
        vkDestroyImage(win->vk_dev, new_img, NULL);
        vk_free_alloc(win, new_alloc);
        return 0;
    }
    vk_transition_image_ex(cb, s->image, VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, s->layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    vk_transition_image_ex(cb, new_img, VK_IMAGE_ASPECT_COLOR_BIT, 0u, mips, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageCopy cp = {
        .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
        .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
        .extent = { .width = s->width, .height = s->height, .depth = 1u },
    };
    vkCmdCopyImage(cb, s->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, new_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &cp);
    int32_t mw = (int32_t)s->width;
    int32_t mh = (int32_t)s->height;
    for (uint32_t lv = 1u; lv < mips; lv++) {
        vk_transition_image_ex(cb, new_img, VK_IMAGE_ASPECT_COLOR_BIT, lv - 1u, 1u, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        int32_t nw = mw > 1 ? mw / 2 : 1;
        int32_t nh = mh > 1 ? mh / 2 : 1;
        VkImageBlit blit = {
            .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = lv - 1u, .baseArrayLayer = 0u, .layerCount = 1u },
            .srcOffsets = { { 0, 0, 0 }, { mw, mh, 1 } },
            .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = lv, .baseArrayLayer = 0u, .layerCount = 1u },
            .dstOffsets = { { 0, 0, 0 }, { nw, nh, 1 } },
        };
        vkCmdBlitImage(cb, new_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, new_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &blit, VK_FILTER_LINEAR);
        vk_transition_image_ex(cb, new_img, VK_IMAGE_ASPECT_COLOR_BIT, lv - 1u, 1u, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        mw = nw; mh = nh;
    }
    vk_transition_image_ex(cb, new_img, VK_IMAGE_ASPECT_COLOR_BIT, mips - 1u, 1u, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    if (use_frame_cb) {
        win->vk_frame_has_cmds = 1;
    } else {
        int mip_ok = vk_end_once(win, cb);
        if (mip_ok <= 0) {
            if (mip_ok != 0) {
                VkCommandBuffer rcb = vk_begin_once(win);
                if (rcb != VK_NULL_HANDLE) {
                    vk_transition_image_ex(rcb, s->image, VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                    if (vk_end_once(win, rcb) > 0) s->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                    else s->layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                } else {
                    s->layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                }
            }
            vkDestroyImageView(win->vk_dev, new_view, NULL);
            vkDestroyImage(win->vk_dev, new_img, NULL);
            vk_free_alloc(win, new_alloc);
            return 0;
        }
    }
    VkImage old_img = s->image;
    FletchVkAlloc old_alloc = s->alloc;
    VkImageView old_view = s->view;
    uint32_t old_mips = s->mip_levels;
    s->image = new_img; s->alloc = new_alloc; s->view = new_view;
    s->mip_levels = mips;
    s->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    if (!vk_replace_tex_desc_deferred(win, s)) {
        s->image = old_img; s->alloc = old_alloc; s->view = old_view;
        s->mip_levels = old_mips;
        if (use_frame_cb) {
            vk_transition_image_ex(cb, s->image, VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            s->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            win->vk_frame_has_cmds = 1;
        } else {
            VkCommandBuffer rcb = vk_begin_once(win);
            if (rcb != VK_NULL_HANDLE) {
                vk_transition_image_ex(rcb, s->image, VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                if (vk_end_once(win, rcb) > 0) s->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                else s->layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            } else {
                s->layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            }
        }
        vk_retire_img_safe(win, new_img, new_view, new_alloc);
        return 0;
    }
    vk_retire_img_safe(win, old_img, old_view, old_alloc);
    return 1;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

void FLETCH_VK_FN(tex_set_wrap)(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->is_depth) return;
    uint8_t nw = (uint8_t)(wrap ? 1u : 0u);
    if (s->wrap == nw) return;
    (void)vk_flush_2d_internal(win);
    uint8_t old_w = s->wrap;
    s->wrap = nw;
    if (!vk_replace_tex_desc_deferred(win, s)) {
        s->wrap = old_w;
    }
#else
    (void)handle; (void)slot; (void)gen; (void)wrap;
#endif
}

void FLETCH_VK_FN(tex_set_anisotropy)(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t aniso) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->is_depth) return;
    uint8_t na = (uint8_t)vk_aniso_bucket(aniso);
    if (s->aniso == na) return;
    (void)vk_flush_2d_internal(win);
    uint8_t old_a = s->aniso;
    s->aniso = na;
    if (!vk_replace_tex_desc_deferred(win, s)) {
        s->aniso = old_a;
    }
#else
    (void)handle; (void)slot; (void)gen; (void)aniso;
#endif
}

static int32_t vk_tex_destroy_internal(uint64_t handle, uint32_t slot, uint32_t gen, int32_t allow_rt_owned) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return 0;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || (!allow_rt_owned && s->rt_owned)) return 0;
    if (win->pbr_normal_slot == slot && win->pbr_normal_gen == gen) { win->pbr_normal_slot = 0u; win->pbr_normal_gen = 0u; }
    if (win->pbr_mr_slot == slot && win->pbr_mr_gen == gen) { win->pbr_mr_slot = 0u; win->pbr_mr_gen = 0u; }
    if (win->pbr_em_slot == slot && win->pbr_em_gen == gen) { win->pbr_em_slot = 0u; win->pbr_em_gen = 0u; }
    if (win->env_map_slot == slot && win->env_map_gen == gen) { win->env_map_slot = 0u; win->env_map_gen = 0u; }
    for (uint32_t ai = 0u; ai < 8u; ai++) {
        if (win->vk_c3d_aux_slot[ai] == slot && win->vk_c3d_aux_gen[ai] == gen) { win->vk_c3d_aux_slot[ai] = 0u; win->vk_c3d_aux_gen[ai] = 0u; }
    }
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        if (win->vk_c2d_aux_slot[ai] == slot && win->vk_c2d_aux_gen[ai] == gen) { win->vk_c2d_aux_slot[ai] = 0u; win->vk_c2d_aux_gen[ai] = 0u; }
    }
    if (win->vk_c3d_depth_slot == slot && win->vk_c3d_depth_gen == gen) { win->vk_c3d_depth_slot = 0u; win->vk_c3d_depth_gen = 0u; }
    if (s->desc != VK_NULL_HANDLE) { vk_retire_desc_safe(win, s->desc); s->desc = VK_NULL_HANDLE; }
    vk_retire_img_safe(win, s->image, s->view, s->alloc);
    s->image = VK_NULL_HANDLE; s->view = VK_NULL_HANDLE; memset(&s->alloc, 0, sizeof(s->alloc));
    s->alive = 0u; s->rt_owned = 0u; s->is_depth = 0u; s->is_compressed = 0u; s->aniso = 0u; s->is_srgb = 0u; s->mip_levels = 0u;
    s->gen = (s->gen == 0xFFFFFFFFu) ? 1u : s->gen + 1u;
    if (win->vk_tex_free_len == win->vk_tex_free_cap) {
        size_t nc = win->vk_tex_free_cap == 0u ? 16u : win->vk_tex_free_cap * 2u;
        uint32_t *nf = realloc(win->vk_tex_free, nc * sizeof(uint32_t));
        if (nf != NULL) { win->vk_tex_free = nf; win->vk_tex_free_cap = nc; }
    }
    if (win->vk_tex_free_len < win->vk_tex_free_cap) win->vk_tex_free[win->vk_tex_free_len++] = slot;
    return win->vk_lost ? 0 : 1;
#else
    (void)handle; (void)slot; (void)gen; (void)allow_rt_owned;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(tex_destroy)(uint64_t handle, uint32_t slot, uint32_t gen) {
    return vk_tex_destroy_internal(handle, slot, gen, 0);
}

int32_t FLETCH_VK_FN(tex_valid)(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return 0;
    return (win->vk_tex[slot].alive && win->vk_tex[slot].gen == gen) ? 1 : 0;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

uint64_t FLETCH_VK_FN(rt_create)(uint64_t handle, uint32_t w, uint32_t h) {
    return FLETCH_VK_FN(rt_create_ex)(handle, w, h, 1u, 0);
}

uint64_t FLETCH_VK_FN(rt_create_msaa)(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples) {
    return FLETCH_VK_FN(rt_create_ex)(handle, w, h, samples, 0);
}

uint64_t FLETCH_VK_FN(rt_create_ex)(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples, int32_t hdr) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || w == 0u || h == 0u) return 0u;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready) return 0u;
    int use_hdr = (hdr != 0 && win->vk_hdr_ok && win->vk_rp_hdr_load != VK_NULL_HANDLE);
    VkFormat color_fmt = use_hdr ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM;
    int msaa_pipes_ok = use_hdr
        ? (win->vk_rp_hdr_msaa_clear != VK_NULL_HANDLE && win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE &&
           win->vk_pipe2d_msaa_hdr[0] != VK_NULL_HANDLE && win->vk_pipe3d_msaa_hdr[0] != VK_NULL_HANDLE &&
           win->vk_pipe3d_inst_msaa_hdr[0] != VK_NULL_HANDLE && win->vk_pipe_sky_msaa_hdr != VK_NULL_HANDLE)
        : (win->vk_rp_msaa_clear != VK_NULL_HANDLE && win->vk_rp_msaa_load != VK_NULL_HANDLE);
    uint32_t msaa = (samples >= 2u && win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT && msaa_pipes_ok) ? (uint32_t)win->vk_msaa_max : 1u;

    uint32_t tslot = 0u;
    if (win->vk_tex_free_len > 0u) tslot = win->vk_tex_free[--win->vk_tex_free_len];
    else {
        if (win->vk_tex_len == win->vk_tex_cap) {
            size_t nc = win->vk_tex_cap == 0u ? 16u : win->vk_tex_cap * 2u;
            FletchVkTexSlot *nt = realloc(win->vk_tex, nc * sizeof(FletchVkTexSlot));
            if (nt == NULL) return 0u;
            memset(nt + win->vk_tex_cap, 0, (nc - win->vk_tex_cap) * sizeof(FletchVkTexSlot));
            win->vk_tex = nt; win->vk_tex_cap = nc;
        }
        tslot = (uint32_t)win->vk_tex_len++;
        win->vk_tex[tslot].gen = 1u;
    }
    // LDR render targets default to Point sampling for pixel-art crispness;
    // scaled/offset FXAA passes override sampling via has_dst bit 1 (force_bilinear).
    FletchVkTexSlot *ts = &win->vk_tex[tslot];
    ts->width = w; ts->height = h; ts->mip_levels = 1u; ts->filter = use_hdr ? 1u : 0u; ts->wrap = 0u; ts->aniso = 0u; ts->is_srgb = 0u; ts->is_compressed = 0u; ts->rt_owned = 1u; ts->is_depth = 0u; ts->layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (!vk_create_image_suballoc(win, w, h, 1u, VK_SAMPLE_COUNT_1_BIT, color_fmt,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &ts->image, &ts->alloc, &ts->view)) {
        ts->rt_owned = 0u;
        vk_reclaim_tex_slot(win, tslot);
        return 0u;
    }
    if (!vk_alloc_tex_desc(win, ts)) {
        ts->alive = 1u;
        (void)vk_tex_destroy_internal(handle, tslot, ts->gen, 1);
        return 0u;
    }
    ts->alive = 1u;

    VkFormatProperties dfp;
    vkGetPhysicalDeviceFormatProperties(win->vk_phys, win->vk_depth_fmt, &dfp);
    const VkFormatFeatureFlags df_xfer = VK_FORMAT_FEATURE_TRANSFER_SRC_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    VkImageUsageFlags d_xfer_use = ((dfp.optimalTilingFeatures & df_xfer) == df_xfer)
        ? (VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)
        : 0u;
    VkImageUsageFlags d_usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | d_xfer_use | (win->vk_depth_sampled_ok ? VK_IMAGE_USAGE_SAMPLED_BIT : 0u);
    VkImage d_img = VK_NULL_HANDLE;
    VkDeviceMemory d_mem = VK_NULL_HANDLE;
    VkImageView d_view = VK_NULL_HANDLE;
    if (!vk_create_image(win, w, h, win->vk_depth_fmt, d_usage, VK_IMAGE_ASPECT_DEPTH_BIT, &d_img, &d_mem, &d_view)) {
        (void)vk_tex_destroy_internal(handle, tslot, ts->gen, 1);
        return 0u;
    }

    uint32_t dslot = 0u;
    uint32_t dgen = 0u;
    if (win->vk_depth_sampled_ok) {
        if (win->vk_tex_free_len > 0u) dslot = win->vk_tex_free[--win->vk_tex_free_len];
        else {
            if (win->vk_tex_len == win->vk_tex_cap) {
                size_t nc = win->vk_tex_cap == 0u ? 16u : win->vk_tex_cap * 2u;
                FletchVkTexSlot *nt = realloc(win->vk_tex, nc * sizeof(FletchVkTexSlot));
                if (nt == NULL) {
                    vkDestroyImageView(win->vk_dev, d_view, NULL);
                    vkDestroyImage(win->vk_dev, d_img, NULL);
                    vkFreeMemory(win->vk_dev, d_mem, NULL);
                    (void)vk_tex_destroy_internal(handle, tslot, ts->gen, 1);
                    return 0u;
                }
                memset(nt + win->vk_tex_cap, 0, (nc - win->vk_tex_cap) * sizeof(FletchVkTexSlot));
                win->vk_tex = nt; win->vk_tex_cap = nc;
            }
            dslot = (uint32_t)win->vk_tex_len++;
            win->vk_tex[dslot].gen = 1u;
        }
        ts = &win->vk_tex[tslot];
        FletchVkTexSlot *ds = &win->vk_tex[dslot];
        ds->image = d_img; ds->alloc = vk_alloc_dedicated(d_mem); ds->view = d_view;
        ds->width = w; ds->height = h; ds->mip_levels = 1u;
        ds->filter = 0u; ds->wrap = 0u; ds->aniso = 0u; ds->is_srgb = 0u; ds->is_compressed = 0u; ds->rt_owned = 1u; ds->is_depth = 1u;
        ds->layout = VK_IMAGE_LAYOUT_UNDEFINED;
        ds->alive = 1u;
        if (!vk_alloc_tex_desc(win, ds)) {
            (void)vk_tex_destroy_internal(handle, dslot, ds->gen, 1);
            (void)vk_tex_destroy_internal(handle, tslot, ts->gen, 1);
            return 0u;
        }
        dgen = ds->gen;
    }



    uint32_t rslot = 0u;
    if (win->vk_rt_free_len > 0u) rslot = win->vk_rt_free[--win->vk_rt_free_len];
    else {
        if (win->vk_rt_len == win->vk_rt_cap) {
            size_t nc = win->vk_rt_cap == 0u ? 8u : win->vk_rt_cap * 2u;
            FletchVkRtSlot *nr = realloc(win->vk_rt, nc * sizeof(FletchVkRtSlot));
            if (nr == NULL) {
                if (dgen != 0u) (void)vk_tex_destroy_internal(handle, dslot, dgen, 1);
                else { vkDestroyImageView(win->vk_dev, d_view, NULL); vkDestroyImage(win->vk_dev, d_img, NULL); vkFreeMemory(win->vk_dev, d_mem, NULL); }
                (void)vk_tex_destroy_internal(handle, tslot, win->vk_tex[tslot].gen, 1);
                return 0u;
            }
            memset(nr + win->vk_rt_cap, 0, (nc - win->vk_rt_cap) * sizeof(FletchVkRtSlot));
            win->vk_rt = nr; win->vk_rt_cap = nc;
        }
        rslot = (uint32_t)win->vk_rt_len++;
        win->vk_rt[rslot].gen = 1u;
    }
    FletchVkRtSlot *rt = &win->vk_rt[rslot];
    rt->depth_img = d_img;
    rt->depth_mem = (dgen != 0u) ? VK_NULL_HANDLE : d_mem;
    rt->depth_view = d_view;
    rt->depth_fb_view = (vk_depth_barrier_aspect(win) != VK_IMAGE_ASPECT_DEPTH_BIT)
        ? vk_create_image_view_2d(win, d_img, win->vk_depth_fmt, vk_depth_barrier_aspect(win))
        : VK_NULL_HANDLE;
    if (vk_depth_barrier_aspect(win) != VK_IMAGE_ASPECT_DEPTH_BIT && rt->depth_fb_view == VK_NULL_HANDLE) {
        if (dgen != 0u) {
            rt->depth_img = VK_NULL_HANDLE; rt->depth_mem = VK_NULL_HANDLE; rt->depth_view = VK_NULL_HANDLE;
            (void)vk_tex_destroy_internal(handle, dslot, dgen, 1);
        } else {
            vkDestroyImageView(win->vk_dev, rt->depth_view, NULL); rt->depth_view = VK_NULL_HANDLE;
            vkDestroyImage(win->vk_dev, rt->depth_img, NULL); rt->depth_img = VK_NULL_HANDLE;
            vkFreeMemory(win->vk_dev, rt->depth_mem, NULL); rt->depth_mem = VK_NULL_HANDLE;
        }
        (void)vk_tex_destroy_internal(handle, tslot, win->vk_tex[tslot].gen, 1);
        vk_reclaim_rt_slot(win, rslot);
        return 0u;
    }
    rt->depth_layout = win->vk_depth_sampled_ok ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
    rt->msaa_depth_sample_view = VK_NULL_HANDLE;
    rt->msaa_depth_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    rt->msaa_depth_dirty = 0u;
    rt->msaa_color_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    rt->depth_res_fb = VK_NULL_HANDLE;
    rt->depth_res_desc = VK_NULL_HANDLE;
    rt->fb = VK_NULL_HANDLE;
    rt->tex_slot = tslot; rt->tex_gen = win->vk_tex[tslot].gen;
    rt->depth_tex_slot = dslot; rt->depth_tex_gen = dgen;
    rt->hdr = use_hdr ? 1u : 0u;
    rt->width = w; rt->height = h; rt->pending_clear = 1;
    rt->msaa_samples = 1u;
    memset(rt->clear_rgba, 0, 4u);

    VkRenderPass rp_1x = use_hdr ? win->vk_rp_hdr_load : win->vk_rp_load;
    VkRenderPass rp_ms = use_hdr ? win->vk_rp_hdr_msaa_load : win->vk_rp_msaa_load;
    if (msaa > 1u) {
        int can_sample_msaa_d = 0;
        if (win->vk_depth_sampled_ok && win->vk_depth_res_pipe != VK_NULL_HANDLE &&
            win->vk_depth_res_dsl != VK_NULL_HANDLE) {
            VkImageFormatProperties ifp;
            if (vkGetPhysicalDeviceImageFormatProperties(win->vk_phys, win->vk_depth_fmt, VK_IMAGE_TYPE_2D,
                    VK_IMAGE_TILING_OPTIMAL,
                    VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, 0u, &ifp) == VK_SUCCESS &&
                (ifp.sampleCounts & win->vk_msaa_max) != 0u) {
                can_sample_msaa_d = 1;
            }
        }
        VkImageUsageFlags md_usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | (can_sample_msaa_d ? VK_IMAGE_USAGE_SAMPLED_BIT : 0u);
        if (vk_create_image_ex(win, w, h, 1u, win->vk_msaa_max, color_fmt,
                VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                VK_IMAGE_ASPECT_COLOR_BIT, &rt->msaa_color_img, &rt->msaa_color_mem, &rt->msaa_color_view) &&
            vk_create_image_ex(win, w, h, 1u, win->vk_msaa_max, win->vk_depth_fmt,
                md_usage, vk_depth_barrier_aspect(win), &rt->msaa_depth_img, &rt->msaa_depth_mem, &rt->msaa_depth_view)) {
            VkImageView views[2] = { rt->msaa_color_view, rt->msaa_depth_view };
            VkFramebufferCreateInfo fbci = {
                .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
                .renderPass = rp_ms,
                .attachmentCount = 2u,
                .pAttachments = views,
                .width = w,
                .height = h,
                .layers = 1u,
            };
            if (vkCreateFramebuffer(win->vk_dev, &fbci, NULL, &rt->fb) == VK_SUCCESS) {
                rt->msaa_samples = msaa;
                if (can_sample_msaa_d) {
                    if (vk_depth_barrier_aspect(win) != VK_IMAGE_ASPECT_DEPTH_BIT) {
                        rt->msaa_depth_sample_view = vk_create_image_view_2d(win, rt->msaa_depth_img, win->vk_depth_fmt, VK_IMAGE_ASPECT_DEPTH_BIT);
                    }
                    VkImageView msaa_d_sample_view = (vk_depth_barrier_aspect(win) != VK_IMAGE_ASPECT_DEPTH_BIT)
                        ? rt->msaa_depth_sample_view
                        : rt->msaa_depth_view;
                    VkImageView dr_att = (rt->depth_fb_view != VK_NULL_HANDLE) ? rt->depth_fb_view : rt->depth_view;
                    VkFramebufferCreateInfo dr_fbci = {
                        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
                        .renderPass = win->vk_rp_depth_res,
                        .attachmentCount = 1u,
                        .pAttachments = &dr_att,
                        .width = w,
                        .height = h,
                        .layers = 1u,
                    };
                    VkDescriptorSetAllocateInfo dr_dsai = {
                        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                        .descriptorPool = win->vk_desc_pool,
                        .descriptorSetCount = 1u,
                        .pSetLayouts = &win->vk_depth_res_dsl,
                    };
                    if (msaa_d_sample_view != VK_NULL_HANDLE) {
                        if (vkCreateFramebuffer(win->vk_dev, &dr_fbci, NULL, &rt->depth_res_fb) == VK_SUCCESS &&
                            vkAllocateDescriptorSets(win->vk_dev, &dr_dsai, &rt->depth_res_desc) == VK_SUCCESS) {
                            VkDescriptorImageInfo dr_ii = {
                                .sampler = win->vk_shadow_sampler,
                                .imageView = msaa_d_sample_view,
                                .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                            };
                            VkWriteDescriptorSet dr_w = {
                                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                .dstSet = rt->depth_res_desc,
                                .dstBinding = 0u,
                                .descriptorCount = 1u,
                                .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                .pImageInfo = &dr_ii,
                            };
                            vkUpdateDescriptorSets(win->vk_dev, 1u, &dr_w, 0u, NULL);
                        } else {
                            if (rt->depth_res_fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(win->vk_dev, rt->depth_res_fb, NULL); rt->depth_res_fb = VK_NULL_HANDLE; }
                            if (rt->depth_res_desc != VK_NULL_HANDLE) { vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, 1u, &rt->depth_res_desc); rt->depth_res_desc = VK_NULL_HANDLE; }
                            if (rt->msaa_depth_sample_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_depth_sample_view, NULL); rt->msaa_depth_sample_view = VK_NULL_HANDLE; }
                        }
                    }
                }
            }
        }
        if (rt->fb == VK_NULL_HANDLE) {
            if (rt->msaa_depth_sample_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_depth_sample_view, NULL); rt->msaa_depth_sample_view = VK_NULL_HANDLE; }
            if (rt->msaa_depth_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_depth_view, NULL); rt->msaa_depth_view = VK_NULL_HANDLE; }
            if (rt->msaa_depth_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, rt->msaa_depth_img, NULL); rt->msaa_depth_img = VK_NULL_HANDLE; }
            if (rt->msaa_depth_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, rt->msaa_depth_mem, NULL); rt->msaa_depth_mem = VK_NULL_HANDLE; }
            if (rt->msaa_color_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_color_view, NULL); rt->msaa_color_view = VK_NULL_HANDLE; }
            if (rt->msaa_color_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, rt->msaa_color_img, NULL); rt->msaa_color_img = VK_NULL_HANDLE; }
            if (rt->msaa_color_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, rt->msaa_color_mem, NULL); rt->msaa_color_mem = VK_NULL_HANDLE; }
        }
    }
    if (rt->fb == VK_NULL_HANDLE) {
        VkImageView views[2] = { win->vk_tex[tslot].view, (rt->depth_fb_view != VK_NULL_HANDLE) ? rt->depth_fb_view : rt->depth_view };
        VkFramebufferCreateInfo fbci = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = rp_1x,
            .attachmentCount = 2u,
            .pAttachments = views,
            .width = w,
            .height = h,
            .layers = 1u,
        };
        if (vkCreateFramebuffer(win->vk_dev, &fbci, NULL, &rt->fb) != VK_SUCCESS) {
            if (rt->depth_fb_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->depth_fb_view, NULL); rt->depth_fb_view = VK_NULL_HANDLE; }
            if (dgen != 0u) {
                rt->depth_img = VK_NULL_HANDLE; rt->depth_mem = VK_NULL_HANDLE; rt->depth_view = VK_NULL_HANDLE;
                (void)vk_tex_destroy_internal(handle, dslot, dgen, 1);
            } else {
                vkDestroyImageView(win->vk_dev, rt->depth_view, NULL); rt->depth_view = VK_NULL_HANDLE;
                vkDestroyImage(win->vk_dev, rt->depth_img, NULL); rt->depth_img = VK_NULL_HANDLE;
                vkFreeMemory(win->vk_dev, rt->depth_mem, NULL); rt->depth_mem = VK_NULL_HANDLE;
            }
            (void)vk_tex_destroy_internal(handle, tslot, win->vk_tex[tslot].gen, 1);
            vk_reclaim_rt_slot(win, rslot);
            return 0u;
        }
    }
    {
        vk_end_active_rp(win);
        VkCommandBuffer cb = vk_ensure_frame_cb(win);
        if (cb == VK_NULL_HANDLE) {
            if (rt->depth_res_fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(win->vk_dev, rt->depth_res_fb, NULL); rt->depth_res_fb = VK_NULL_HANDLE; }
            if (rt->depth_res_desc != VK_NULL_HANDLE) { vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, 1u, &rt->depth_res_desc); rt->depth_res_desc = VK_NULL_HANDLE; }
            if (rt->fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(win->vk_dev, rt->fb, NULL); rt->fb = VK_NULL_HANDLE; }
            if (rt->msaa_depth_sample_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_depth_sample_view, NULL); rt->msaa_depth_sample_view = VK_NULL_HANDLE; }
            if (rt->msaa_depth_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_depth_view, NULL); rt->msaa_depth_view = VK_NULL_HANDLE; }
            if (rt->msaa_depth_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, rt->msaa_depth_img, NULL); rt->msaa_depth_img = VK_NULL_HANDLE; }
            if (rt->msaa_depth_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, rt->msaa_depth_mem, NULL); rt->msaa_depth_mem = VK_NULL_HANDLE; }
            if (rt->msaa_color_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_color_view, NULL); rt->msaa_color_view = VK_NULL_HANDLE; }
            if (rt->msaa_color_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, rt->msaa_color_img, NULL); rt->msaa_color_img = VK_NULL_HANDLE; }
            if (rt->msaa_color_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, rt->msaa_color_mem, NULL); rt->msaa_color_mem = VK_NULL_HANDLE; }
            if (rt->depth_fb_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->depth_fb_view, NULL); rt->depth_fb_view = VK_NULL_HANDLE; }
            if (dgen != 0u) {
                rt->depth_img = VK_NULL_HANDLE; rt->depth_mem = VK_NULL_HANDLE; rt->depth_view = VK_NULL_HANDLE;
                (void)vk_tex_destroy_internal(handle, dslot, dgen, 1);
            } else {
                vkDestroyImageView(win->vk_dev, rt->depth_view, NULL); rt->depth_view = VK_NULL_HANDLE;
                vkDestroyImage(win->vk_dev, rt->depth_img, NULL); rt->depth_img = VK_NULL_HANDLE;
                vkFreeMemory(win->vk_dev, rt->depth_mem, NULL); rt->depth_mem = VK_NULL_HANDLE;
            }
            (void)vk_tex_destroy_internal(handle, tslot, win->vk_tex[tslot].gen, 1);
            vk_reclaim_rt_slot(win, rslot);
            return 0u;
        }
        vk_transition_image(cb, win->vk_tex[tslot].image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        win->vk_tex[tslot].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        if (win->vk_depth_sampled_ok) {
            vk_transition_image_ex(cb, d_img, vk_depth_barrier_aspect(win), 0u, 1u,
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (dgen != 0u) win->vk_tex[dslot].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            rt->depth_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        win->vk_frame_has_cmds = 1;
    }
    rt->alive = 1u;
    return (uint64_t)rslot | ((uint64_t)rt->gen << 32u);
#else
    (void)handle; (void)w; (void)h; (void)samples; (void)hdr;
    return 0u;
#endif
}

uint64_t FLETCH_VK_FN(rt_depth_tex_packed)(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {

#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || rt_gen == 0u) return 0u;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || rt_slot >= win->vk_rt_len) return 0u;
    FletchVkRtSlot *rt = &win->vk_rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen || rt->depth_tex_gen == 0u) return 0u;
    if (rt->msaa_samples > 1u && rt->depth_res_fb == VK_NULL_HANDLE) return 0u;
    return (uint64_t)rt->depth_tex_slot | ((uint64_t)rt->depth_tex_gen << 32u);
#else
    (void)handle; (void)rt_slot; (void)rt_gen;
    return 0u;
#endif
}

uint64_t FLETCH_VK_FN(rt_tex_packed)(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || rt_gen == 0u) return 0u;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || rt_slot >= win->vk_rt_len) return 0u;
    FletchVkRtSlot *rt = &win->vk_rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0u;
    return (uint64_t)rt->tex_slot | ((uint64_t)rt->tex_gen << 32u);
#else
    (void)handle; (void)rt_slot; (void)rt_gen;
    return 0u;
#endif
}

int32_t FLETCH_VK_FN(rt_destroy)(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || rt_gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || rt_slot >= win->vk_rt_len) return 0;
    for (int32_t si = 0; si < win->vk_rt_depth; si++) {
        if (win->vk_rt_stack[si] == (int32_t)rt_slot) return 0;
    }
    FletchVkRtSlot *rt = &win->vk_rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0;
    vk_retire_fb_safe(win, rt->depth_res_fb); rt->depth_res_fb = VK_NULL_HANDLE;
    if (rt->depth_res_desc != VK_NULL_HANDLE) { vk_retire_desc_safe(win, rt->depth_res_desc); rt->depth_res_desc = VK_NULL_HANDLE; }
    vk_retire_fb_safe(win, rt->fb); rt->fb = VK_NULL_HANDLE;
    if (rt->msaa_depth_sample_view != VK_NULL_HANDLE) {
        vk_retire_img_safe(win, VK_NULL_HANDLE, rt->msaa_depth_sample_view, vk_alloc_dedicated(VK_NULL_HANDLE));
        rt->msaa_depth_sample_view = VK_NULL_HANDLE;
    }
    vk_retire_img_safe(win, rt->msaa_depth_img, rt->msaa_depth_view, vk_alloc_dedicated(rt->msaa_depth_mem));
    rt->msaa_depth_img = VK_NULL_HANDLE; rt->msaa_depth_view = VK_NULL_HANDLE; rt->msaa_depth_mem = VK_NULL_HANDLE;
    vk_retire_img_safe(win, rt->msaa_color_img, rt->msaa_color_view, vk_alloc_dedicated(rt->msaa_color_mem));
    rt->msaa_color_img = VK_NULL_HANDLE; rt->msaa_color_view = VK_NULL_HANDLE; rt->msaa_color_mem = VK_NULL_HANDLE;
    rt->msaa_samples = 1u;
    if (rt->depth_fb_view != VK_NULL_HANDLE) {
        vk_retire_img_safe(win, VK_NULL_HANDLE, rt->depth_fb_view, vk_alloc_dedicated(VK_NULL_HANDLE));
        rt->depth_fb_view = VK_NULL_HANDLE;
    }
    if (rt->depth_tex_gen != 0u) {
        rt->depth_img = VK_NULL_HANDLE;
        rt->depth_mem = VK_NULL_HANDLE;
        rt->depth_view = VK_NULL_HANDLE;
        (void)vk_tex_destroy_internal(handle, rt->depth_tex_slot, rt->depth_tex_gen, 1);
    } else {
        vk_retire_img_safe(win, rt->depth_img, rt->depth_view, vk_alloc_dedicated(rt->depth_mem));
        rt->depth_img = VK_NULL_HANDLE; rt->depth_view = VK_NULL_HANDLE; rt->depth_mem = VK_NULL_HANDLE;
    }
    rt->depth_tex_slot = 0u;
    rt->depth_tex_gen = 0u;
    rt->hdr = 0u;
    (void)vk_tex_destroy_internal(handle, rt->tex_slot, rt->tex_gen, 1);
    rt->gen = (rt->gen == 0xFFFFFFFFu) ? 1u : rt->gen + 1u;
    vk_reclaim_rt_slot(win, rt_slot);
    return win->vk_lost ? 0 : 1;
#else
    (void)handle; (void)rt_slot; (void)rt_gen;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(rt_valid)(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || rt_gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || rt_slot >= win->vk_rt_len) return 0;
    return (win->vk_rt[rt_slot].alive && win->vk_rt[rt_slot].gen == rt_gen) ? 1 : 0;
#else
    (void)handle; (void)rt_slot; (void)rt_gen;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(rt_copy_depth)(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || src_gen == 0u || dst_gen == 0u || src_slot == dst_slot) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || src_slot >= win->vk_rt_len || dst_slot >= win->vk_rt_len) return 0;
    FletchVkRtSlot *src = &win->vk_rt[src_slot];
    FletchVkRtSlot *dst = &win->vk_rt[dst_slot];
    if (!src->alive || src->gen != src_gen || !dst->alive || dst->gen != dst_gen) return 0;
    if (src->width == 0u || src->height == 0u || src->width != dst->width || src->height != dst->height) return 0;
    for (int32_t si = 0; si < win->vk_rt_depth; si++) {
        if (win->vk_rt_stack[si] == (int32_t)src_slot || win->vk_rt_stack[si] == (int32_t)dst_slot) return 0;
    }
    if (src->depth_img == VK_NULL_HANDLE || dst->depth_img == VK_NULL_HANDLE) return 0;
    if (dst->msaa_samples > 1u) return 0;
    if (src->msaa_samples > 1u && src->depth_res_fb == VK_NULL_HANDLE) return 0;
    VkFormatProperties dfp;
    vkGetPhysicalDeviceFormatProperties(win->vk_phys, win->vk_depth_fmt, &dfp);
    const VkFormatFeatureFlags df_xfer = VK_FORMAT_FEATURE_TRANSFER_SRC_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    if ((dfp.optimalTilingFeatures & df_xfer) != df_xfer) return 0;
    if (!vk_flush_2d_internal(win)) return 0;
    vk_end_active_rp(win);
    if (src->msaa_samples > 1u && src->msaa_depth_dirty) vk_resolve_rt_depth_now(win, src);
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) return 0;
    int clear_dst_color = (dst->pending_clear != 0 && dst->tex_slot < win->vk_tex_len && win->vk_tex[dst->tex_slot].image != VK_NULL_HANDLE);
    if (clear_dst_color) {
        FletchVkTexSlot *dts = &win->vk_tex[dst->tex_slot];
        vk_transition_image(cb, dts->image, dts->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkClearColorValue cv;
        memset(&cv, 0, sizeof(cv));
        cv.float32[0] = (float)dst->clear_rgba[0] / 255.0f;
        cv.float32[1] = (float)dst->clear_rgba[1] / 255.0f;
        cv.float32[2] = (float)dst->clear_rgba[2] / 255.0f;
        cv.float32[3] = (float)dst->clear_rgba[3] / 255.0f;
        VkImageSubresourceRange cr = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0u,
            .levelCount = 1u,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        };
        vkCmdClearColorImage(cb, dts->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cv, 1u, &cr);
        vk_transition_image(cb, dts->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    VkImageAspectFlags aspect = vk_depth_barrier_aspect(win);
    VkImageLayout end_layout = win->vk_depth_sampled_ok
        ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    int copied_src = (src->pending_clear == 0 && src->depth_layout != VK_IMAGE_LAYOUT_UNDEFINED);
    if (copied_src) {
        vk_transition_image_ex(cb, src->depth_img, aspect, 0u, 1u, src->depth_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        vk_transition_image_ex(cb, dst->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageCopy region;
        memset(&region, 0, sizeof(region));
        region.srcSubresource.aspectMask = aspect;
        region.srcSubresource.layerCount = 1u;
        region.dstSubresource.aspectMask = aspect;
        region.dstSubresource.layerCount = 1u;
        region.extent.width = src->width;
        region.extent.height = src->height;
        region.extent.depth = 1u;
        vkCmdCopyImage(cb, src->depth_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst->depth_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &region);
        vk_transition_image_ex(cb, src->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, end_layout);
        vk_transition_image_ex(cb, dst->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, end_layout);
    } else {
        vk_transition_image_ex(cb, dst->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkClearDepthStencilValue dsv = { .depth = 1.0f, .stencil = 0u };
        VkImageSubresourceRange dr = {
            .aspectMask = aspect,
            .baseMipLevel = 0u,
            .levelCount = 1u,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        };
        vkCmdClearDepthStencilImage(cb, dst->depth_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &dsv, 1u, &dr);
        vk_transition_image_ex(cb, dst->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, end_layout);
    }
    if (copied_src) {
        src->depth_layout = end_layout;
        if (src->depth_tex_gen != 0u && src->depth_tex_slot < win->vk_tex_len) {
            win->vk_tex[src->depth_tex_slot].layout = end_layout;
        }
    }
    dst->depth_layout = end_layout;
    if (dst->depth_tex_gen != 0u && dst->depth_tex_slot < win->vk_tex_len) {
        win->vk_tex[dst->depth_tex_slot].layout = end_layout;
    }
    if (clear_dst_color) {
        dst->pending_clear = 0;
        win->vk_tex[dst->tex_slot].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    win->vk_frame_has_cmds = 1;
    return 1;
#else
    (void)handle; (void)src_slot; (void)src_gen; (void)dst_slot; (void)dst_gen;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(rt_copy_color)(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || src_gen == 0u || dst_gen == 0u || src_slot == dst_slot) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || src_slot >= win->vk_rt_len || dst_slot >= win->vk_rt_len) return 0;
    FletchVkRtSlot *src = &win->vk_rt[src_slot];
    FletchVkRtSlot *dst = &win->vk_rt[dst_slot];
    if (!src->alive || src->gen != src_gen || !dst->alive || dst->gen != dst_gen) return 0;
    if (src->hdr != dst->hdr) return 0;
    if (src->width == 0u || src->height == 0u || src->width != dst->width || src->height != dst->height) return 0;
    for (int32_t si = 0; si < win->vk_rt_depth; si++) {
        if (win->vk_rt_stack[si] == (int32_t)src_slot || win->vk_rt_stack[si] == (int32_t)dst_slot) return 0;
    }
    if (dst->msaa_samples > 1u) return 0;
    if (src->tex_slot >= win->vk_tex_len || dst->tex_slot >= win->vk_tex_len) return 0;
    FletchVkTexSlot *stx = &win->vk_tex[src->tex_slot];
    FletchVkTexSlot *dtx = &win->vk_tex[dst->tex_slot];
    if (!stx->alive || stx->gen != src->tex_gen || stx->image == VK_NULL_HANDLE) return 0;
    if (!dtx->alive || dtx->gen != dst->tex_gen || dtx->image == VK_NULL_HANDLE) return 0;
    if (!vk_flush_2d_internal(win)) return 0;
    vk_end_active_rp(win);
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) return 0;
    int copied_src = (src->pending_clear == 0 && stx->layout != VK_IMAGE_LAYOUT_UNDEFINED);
    if (copied_src) {
        vk_transition_image(cb, stx->image, stx->layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        vk_transition_image(cb, dtx->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageCopy region;
        memset(&region, 0, sizeof(region));
        region.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.srcSubresource.layerCount = 1u;
        region.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.dstSubresource.layerCount = 1u;
        region.extent.width = src->width;
        region.extent.height = src->height;
        region.extent.depth = 1u;
        vkCmdCopyImage(cb, stx->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dtx->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &region);
        vk_transition_image(cb, stx->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        vk_transition_image(cb, dtx->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        stx->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    } else {
        vk_transition_image(cb, dtx->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkClearColorValue cv;
        memset(&cv, 0, sizeof(cv));
        cv.float32[0] = (float)src->clear_rgba[0] / 255.0f;
        cv.float32[1] = (float)src->clear_rgba[1] / 255.0f;
        cv.float32[2] = (float)src->clear_rgba[2] / 255.0f;
        cv.float32[3] = (float)src->clear_rgba[3] / 255.0f;
        VkImageSubresourceRange cr = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0u,
            .levelCount = 1u,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        };
        vkCmdClearColorImage(cb, dtx->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cv, 1u, &cr);
        vk_transition_image(cb, dtx->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    dtx->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    if (dst->pending_clear != 0 && dst->depth_img != VK_NULL_HANDLE) {
        VkImageAspectFlags aspect = vk_depth_barrier_aspect(win);
        VkImageLayout end_layout = win->vk_depth_sampled_ok
            ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
            : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        vk_transition_image_ex(cb, dst->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkClearDepthStencilValue dsv = { .depth = 1.0f, .stencil = 0u };
        VkImageSubresourceRange dr = {
            .aspectMask = aspect,
            .baseMipLevel = 0u,
            .levelCount = 1u,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        };
        vkCmdClearDepthStencilImage(cb, dst->depth_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &dsv, 1u, &dr);
        vk_transition_image_ex(cb, dst->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, end_layout);
        dst->depth_layout = end_layout;
        if (dst->depth_tex_gen != 0u && dst->depth_tex_slot < win->vk_tex_len) {
            win->vk_tex[dst->depth_tex_slot].layout = end_layout;
        }
    }
    dst->pending_clear = 0;
    win->vk_frame_has_cmds = 1;
    return 1;
#else
    (void)handle; (void)src_slot; (void)src_gen; (void)dst_slot; (void)dst_gen;
    return 0;
#endif
}

#if FLETCH_HAVE_VK_RENDER
static VkImageView vk_capture_screen_grab(
    FLETCH_VK_WIN *win,
    VkCommandBuffer cb,
    VkImage src_img,
    VkImageLayout *io_layout,
    uint32_t w,
    uint32_t h,
    VkFormat fmt,
    int is_msaa,
    int pend_clear,
    const uint8_t *clr
) {
    if (cb == VK_NULL_HANDLE || io_layout == NULL || w == 0u || h == 0u) return VK_NULL_HANDLE;
    vk_end_active_rp(win);
    VkImageLayout src_layout = *io_layout;
    if (win->vk_screen_grab_view == VK_NULL_HANDLE ||
        win->vk_screen_grab_w != w ||
        win->vk_screen_grab_h != h ||
        win->vk_screen_grab_fmt != fmt) {
        if (win->vk_screen_grab_img != VK_NULL_HANDLE || win->vk_screen_grab_view != VK_NULL_HANDLE || win->vk_screen_grab_mem != VK_NULL_HANDLE) {
            vk_retire_img_safe(win, win->vk_screen_grab_img, win->vk_screen_grab_view, vk_alloc_dedicated(win->vk_screen_grab_mem));
            win->vk_screen_grab_img = VK_NULL_HANDLE;
            win->vk_screen_grab_view = VK_NULL_HANDLE;
            win->vk_screen_grab_mem = VK_NULL_HANDLE;
            win->vk_screen_grab_layout = VK_IMAGE_LAYOUT_UNDEFINED;
        }
        if (!vk_create_image(win, w, h, fmt,
                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                VK_IMAGE_ASPECT_COLOR_BIT,
                &win->vk_screen_grab_img, &win->vk_screen_grab_mem, &win->vk_screen_grab_view)) {
            win->vk_screen_grab_w = 0u;
            win->vk_screen_grab_h = 0u;
            win->vk_screen_grab_fmt = VK_FORMAT_UNDEFINED;
            win->vk_screen_grab_layout = VK_IMAGE_LAYOUT_UNDEFINED;
            return VK_NULL_HANDLE;
        }
        win->vk_screen_grab_w = w;
        win->vk_screen_grab_h = h;
        win->vk_screen_grab_fmt = fmt;
        win->vk_screen_grab_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    }
    if (pend_clear || src_layout == VK_IMAGE_LAYOUT_UNDEFINED) {
        vk_transition_image(cb, win->vk_screen_grab_img, win->vk_screen_grab_layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkClearColorValue cv;
        memset(&cv, 0, sizeof(cv));
        cv.float32[0] = (float)clr[0] / 255.0f;
        cv.float32[1] = (float)clr[1] / 255.0f;
        cv.float32[2] = (float)clr[2] / 255.0f;
        cv.float32[3] = (float)clr[3] / 255.0f;
        VkImageSubresourceRange cr = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0u,
            .levelCount = 1u,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        };
        vkCmdClearColorImage(cb, win->vk_screen_grab_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cv, 1u, &cr);
        vk_transition_image(cb, win->vk_screen_grab_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        win->vk_screen_grab_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    } else {
        vk_transition_image(cb, src_img, src_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        vk_transition_image(cb, win->vk_screen_grab_img, win->vk_screen_grab_layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        if (is_msaa) {
            VkImageResolve res = {
                .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
                .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
                .extent = { .width = w, .height = h, .depth = 1u },
            };
            vkCmdResolveImage(cb, src_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, win->vk_screen_grab_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &res);
        } else {
            VkImageCopy region;
            memset(&region, 0, sizeof(region));
            region.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            region.srcSubresource.layerCount = 1u;
            region.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            region.dstSubresource.layerCount = 1u;
            region.extent.width = w;
            region.extent.height = h;
            region.extent.depth = 1u;
            vkCmdCopyImage(cb, src_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, win->vk_screen_grab_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &region);
        }
        vk_transition_image(cb, src_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        *io_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        vk_transition_image(cb, win->vk_screen_grab_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        win->vk_screen_grab_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    win->vk_frame_has_cmds = 1;
    return win->vk_screen_grab_view;
}
#endif

int32_t FLETCH_VK_FN(rt_begin)(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || rt_gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_rt_depth >= 4 || rt_slot >= win->vk_rt_len) return 0;
    FletchVkRtSlot *rt = &win->vk_rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0;
    for (int si = 0; si < win->vk_rt_depth; si++) {
        if (win->vk_rt_stack[si] == (int32_t)rt_slot) return 0;
    }
    if (!vk_flush_2d_internal(win)) return 0;
    vk_end_active_rp(win);
    win->vk_rt_stack[win->vk_rt_depth++] = (int32_t)rt_slot;
    return 1;
#else
    (void)handle; (void)rt_slot; (void)rt_gen;
    return 0;
#endif
}

void FLETCH_VK_FN(rt_pop_discard)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (win->vk_rt_depth <= 0) return;
    FLETCH_VK_FN(clear_2d)(handle);
    vk_end_active_rp(win);
    int32_t rt_i = win->vk_rt_stack[--win->vk_rt_depth];
    if (rt_i >= 0 && (size_t)rt_i < win->vk_rt_len) {
        win->vk_rt[rt_i].pending_clear = 0;
    }
#else
    (void)handle;
#endif
}

int32_t FLETCH_VK_FN(rt_end)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (win->vk_rt_depth <= 0) return 0;
    if (win->vk_lost || !win->vk_ready) {
        FLETCH_VK_FN(rt_pop_discard)(handle);
        return 0;
    }
    int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
    FletchVkRtSlot *rt = &win->vk_rt[rt_i];
    if (!rt->alive || rt->tex_slot >= win->vk_tex_len) { FLETCH_VK_FN(rt_pop_discard)(handle); return 0; }
    FletchVkTexSlot *tx = &win->vk_tex[rt->tex_slot];
    if (!tx->alive || tx->gen != rt->tex_gen) { FLETCH_VK_FN(rt_pop_discard)(handle); return 0; }
    if (!vk_flush_2d_internal(win)) {
        FLETCH_VK_FN(rt_pop_discard)(handle);
        return 0;
    }
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) {
        FLETCH_VK_FN(rt_pop_discard)(handle);
        return 0;
    }
    vk_end_active_rp(win);
    --win->vk_rt_depth;
    int did_msaa_clear = 0;
    int is_hdr = (rt->hdr != 0u);
    VkImageAspectFlags d_aspect = vk_depth_barrier_aspect(win);
    VkImageLayout msaa_src_layout = rt->msaa_color_layout;
    if (rt->msaa_samples > 1u && rt->msaa_color_img != VK_NULL_HANDLE) {
        if (rt->pending_clear || msaa_src_layout == VK_IMAGE_LAYOUT_UNDEFINED) {
            VkClearValue clears[2];
            clears[0].color.float32[0] = (float)rt->clear_rgba[0] / 255.0f;
            clears[0].color.float32[1] = (float)rt->clear_rgba[1] / 255.0f;
            clears[0].color.float32[2] = (float)rt->clear_rgba[2] / 255.0f;
            clears[0].color.float32[3] = (float)rt->clear_rgba[3] / 255.0f;
            clears[1].depthStencil.depth = 1.0f;
            clears[1].depthStencil.stencil = 0u;
            VkRenderPassBeginInfo rpbi = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = vk_active_rp(win, 1, 1, is_hdr),
                .framebuffer = rt->fb,
                .renderArea = { .offset = { 0, 0 }, .extent = { rt->width, rt->height } },
                .clearValueCount = 2u,
                .pClearValues = clears,
            };
            vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdEndRenderPass(cb);
            msaa_src_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            rt->msaa_depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            did_msaa_clear = 1;
        }
        vk_transition_image(cb, rt->msaa_color_img, msaa_src_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        vk_transition_image(cb, tx->image, tx->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageResolve res = {
            .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
            .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
            .extent = { .width = rt->width, .height = rt->height, .depth = 1u },
        };
        vkCmdResolveImage(cb, rt->msaa_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, tx->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &res);
        vk_transition_image(cb, rt->msaa_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        vk_transition_image(cb, tx->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (rt->depth_res_fb != VK_NULL_HANDLE && rt->depth_res_desc != VK_NULL_HANDLE &&
            win->vk_depth_res_pipe != VK_NULL_HANDLE && rt->msaa_depth_img != VK_NULL_HANDLE) {
            if (!rt->msaa_depth_dirty) {
                rt->msaa_depth_dirty = 1u;
                win->vk_msaa_dirty_rt_count++;
            }
        }
        if (did_msaa_clear) rt->pending_clear = 0;
        rt->msaa_color_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        tx->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        win->vk_frame_has_cmds = 1;
        return 1;
    } else {
        int did_clear = 0;
        VkImageLayout src_l = tx->layout;
        if (rt->pending_clear || src_l == VK_IMAGE_LAYOUT_UNDEFINED) {
            VkClearValue clears[2];
            clears[0].color.float32[0] = (float)rt->clear_rgba[0] / 255.0f;
            clears[0].color.float32[1] = (float)rt->clear_rgba[1] / 255.0f;
            clears[0].color.float32[2] = (float)rt->clear_rgba[2] / 255.0f;
            clears[0].color.float32[3] = (float)rt->clear_rgba[3] / 255.0f;
            clears[1].depthStencil.depth = 1.0f;
            clears[1].depthStencil.stencil = 0u;
            VkRenderPassBeginInfo rpbi = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = vk_active_rp(win, 1, 0, is_hdr),
                .framebuffer = rt->fb,
                .renderArea = { .offset = { 0, 0 }, .extent = { rt->width, rt->height } },
                .clearValueCount = 2u,
                .pClearValues = clears,
            };
            vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdEndRenderPass(cb);
            src_l = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            rt->depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            did_clear = 1;
        }
        vk_transition_image(cb, tx->image, src_l, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (rt->depth_img != VK_NULL_HANDLE && win->vk_depth_sampled_ok && rt->depth_layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
            vk_transition_image_ex(cb, rt->depth_img, d_aspect, 0u, 1u,
                rt->depth_layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        if (did_clear) rt->pending_clear = 0;
        tx->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        if (rt->depth_img != VK_NULL_HANDLE && win->vk_depth_sampled_ok) {
            rt->depth_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            if (rt->depth_tex_gen != 0u && rt->depth_tex_slot < win->vk_tex_len) {
                win->vk_tex[rt->depth_tex_slot].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            }
        }
        win->vk_frame_has_cmds = 1;
        return 1;
    }
#else
    (void)handle;
    return 0;
#endif
}

void FLETCH_VK_FN(set_blend_mode)(uint64_t handle, uint32_t mode) {
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    uint32_t nm = mode < 7u ? mode : 0u;
    if (win->blend_mode == nm) return;
#if FLETCH_HAVE_VK_RENDER
    (void)vk_flush_2d_internal(win);
#endif
    win->blend_mode = nm;
}

void FLETCH_VK_FN(set_stencil_mode)(uint64_t handle, uint32_t mode, uint32_t ref_val) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    uint32_t nm = mode <= 4u ? mode : 0u;
    uint32_t nr = ref_val & 0xFFu;
    if (win->stencil_mode == nm && win->stencil_ref == nr) return;
    (void)vk_flush_2d_internal(win);
    win->stencil_mode = nm;
    win->stencil_ref = nr;
#else
    (void)handle; (void)mode; (void)ref_val;
#endif
}

void FLETCH_VK_FN(clear_stencil)(uint64_t handle, uint32_t val) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost) return;
    (void)vk_flush_2d_internal(win);
    if ((vk_depth_barrier_aspect(win) & VK_IMAGE_ASPECT_STENCIL_BIT) == 0u) return;
    VkImage img = VK_NULL_HANDLE;
    VkImageLayout *layout = NULL;
    VkFramebuffer fb = VK_NULL_HANDLE;
    uint32_t aw = 0u, ah = 0u;
    int32_t *pend_clear = NULL;
    uint8_t *clr = NULL;
    vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
    if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) return;
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) return;
    int is_msaa = (vk_active_msaa(win) > 1u);
    int is_hdr = vk_active_is_hdr(win);
    int was_clear = (*pend_clear || *layout == VK_IMAGE_LAYOUT_UNDEFINED);
    if (!vk_begin_color_rp(win, cb, img, layout, fb, aw, ah, pend_clear, clr, is_msaa, is_hdr)) return;
    if (!was_clear || (val & 0xFFu) != 0u) {
        VkClearAttachment ca = {
            .aspectMask = VK_IMAGE_ASPECT_STENCIL_BIT,
            .clearValue = { .depthStencil = { .depth = 1.0f, .stencil = val & 0xFFu } },
        };
        VkClearRect cr = { .rect = { .offset = { 0, 0 }, .extent = { aw, ah } }, .baseArrayLayer = 0u, .layerCount = 1u };
        vkCmdClearAttachments(cb, 1u, &ca, 1u, &cr);
    }
#else
    (void)handle; (void)val;
#endif
}

void FLETCH_VK_FN(set_render_state_3d)(uint64_t handle, uint32_t depth_test, uint32_t depth_write, uint32_t cull_mode, uint32_t blend_mode) {
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    win->rs3d_depth_test = depth_test <= 2u ? depth_test : 0u;
    win->rs3d_depth_no_write = depth_write ? 0u : 1u;
    win->rs3d_cull_mode = cull_mode <= 2u ? cull_mode : 0u;
    win->rs3d_blend_mode = blend_mode <= 3u ? blend_mode : 0u;
}


void FLETCH_VK_FN(set_scissor)(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    int32_t ne = enabled ? 1 : 0;
    if (win->scissor_enabled == ne && win->scissor_x == x && win->scissor_y == y && win->scissor_w == w && win->scissor_h == h) return;
#if FLETCH_HAVE_VK_RENDER
    (void)vk_flush_2d_internal(win);
#endif
    win->scissor_enabled = ne;
    win->scissor_x = x;
    win->scissor_y = y;
    win->scissor_w = w;
    win->scissor_h = h;
}

void FLETCH_VK_FN(set_camera_2d)(
    uint64_t handle,
    float target_x,
    float target_y,
    float offset_x,
    float offset_y,
    float zoom,
    float rot_sin,
    float rot_cos
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    win->cam2d_active = 1;
    win->cam2d_tx = target_x;
    win->cam2d_ty = target_y;
    win->cam2d_ox = offset_x;
    win->cam2d_oy = offset_y;
    win->cam2d_zoom = zoom;
    win->cam2d_sin = rot_sin;
    win->cam2d_cos = rot_cos;
#else
    (void)handle; (void)target_x; (void)target_y; (void)offset_x; (void)offset_y; (void)zoom; (void)rot_sin; (void)rot_cos;
#endif
}

void FLETCH_VK_FN(clear_camera_2d)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    ((FLETCH_VK_WIN *)(uintptr_t)handle)->cam2d_active = 0;
#else
    (void)handle;
#endif
}

void FLETCH_VK_FN(clear_2d)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    if (win->vk_frame_recording) {
        f->vb2d_off = win->staged_2d_vstart;
        f->ib2d_off = win->staged_2d_istart;
    } else {
        win->staged_2d_vstart = 0u;
        win->staged_2d_istart = 0u;
    }
    win->staged_2d_vcount = 0u;
    win->staged_2d_icount = 0u;
    win->staged_2d_cmd_len = 0u;
    win->cam2d_active = 0;
#else
    (void)handle;
#endif
}

int32_t FLETCH_VK_FN(push_triangle_2d)(
    uint64_t handle,
    const FLETCH_VK_TYPE(Vertex2D) *v0,
    const FLETCH_VK_TYPE(Vertex2D) *v1,
    const FLETCH_VK_TYPE(Vertex2D) *v2,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || v0 == NULL || v1 == NULL || v2 == NULL) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost) return 0;
    if (UINT32_MAX - win->staged_2d_vcount < 3u || UINT32_MAX - win->staged_2d_icount < 3u) return 0;
    const size_t vbytes = 3u * sizeof(FLETCH_VK_TYPE(Vertex2D));
    const size_t ibytes = 3u * sizeof(uint32_t);
    if (!vk_ensure_2d_ring_space(win, vbytes, ibytes)) return 0;
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    FLETCH_VK_TYPE(Vertex2D) *dstV = (FLETCH_VK_TYPE(Vertex2D) *)(f->vb2d_ptr + f->vb2d_off);
    uint32_t *dstI = (uint32_t *)(f->ib2d_ptr + f->ib2d_off);
    if (win->cam2d_active) {
        dstV[0] = vk_apply_cam2d(win, *v0);
        dstV[1] = vk_apply_cam2d(win, *v1);
        dstV[2] = vk_apply_cam2d(win, *v2);
    } else {
        dstV[0] = *v0; dstV[1] = *v1; dstV[2] = *v2;
    }
    uint32_t base = win->staged_2d_vcount;
    dstI[0] = base; dstI[1] = base + 1u; dstI[2] = base + 2u;
    if (!vk_append_staged_2d_cmd(win, tex_slot, tex_gen, 3u)) return 0;
    f->vb2d_off += vbytes;
    f->ib2d_off += ibytes;
    win->staged_2d_vcount = base + 3u;
    win->staged_2d_icount += 3u;
    return 1;
#else
    (void)handle; (void)v0; (void)v1; (void)v2; (void)tex_slot; (void)tex_gen;
    return 1;
#endif
}

int32_t FLETCH_VK_FN(push_quad_2d)(
    uint64_t handle,
    const FLETCH_VK_TYPE(Vertex2D) *v0,
    const FLETCH_VK_TYPE(Vertex2D) *v1,
    const FLETCH_VK_TYPE(Vertex2D) *v2,
    const FLETCH_VK_TYPE(Vertex2D) *v3,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || v0 == NULL || v1 == NULL || v2 == NULL || v3 == NULL) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost) return 0;
    if (UINT32_MAX - win->staged_2d_vcount < 4u || UINT32_MAX - win->staged_2d_icount < 6u) return 0;
    const size_t vbytes = 4u * sizeof(FLETCH_VK_TYPE(Vertex2D));
    const size_t ibytes = 6u * sizeof(uint32_t);
    if (!vk_ensure_2d_ring_space(win, vbytes, ibytes)) return 0;
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    FLETCH_VK_TYPE(Vertex2D) *dstV = (FLETCH_VK_TYPE(Vertex2D) *)(f->vb2d_ptr + f->vb2d_off);
    uint32_t *dstI = (uint32_t *)(f->ib2d_ptr + f->ib2d_off);
    if (win->cam2d_active) {
        dstV[0] = vk_apply_cam2d(win, *v0);
        dstV[1] = vk_apply_cam2d(win, *v1);
        dstV[2] = vk_apply_cam2d(win, *v2);
        dstV[3] = vk_apply_cam2d(win, *v3);
    } else {
        dstV[0] = *v0; dstV[1] = *v1; dstV[2] = *v2; dstV[3] = *v3;
    }
    uint32_t base = win->staged_2d_vcount;
    dstI[0] = base; dstI[1] = base + 1u; dstI[2] = base + 2u;
    dstI[3] = base; dstI[4] = base + 2u; dstI[5] = base + 3u;
    if (!vk_append_staged_2d_cmd(win, tex_slot, tex_gen, 6u)) return 0;
    f->vb2d_off += vbytes;
    f->ib2d_off += ibytes;
    win->staged_2d_vcount = base + 4u;
    win->staged_2d_icount += 6u;
    return 1;
#else
    (void)handle; (void)v0; (void)v1; (void)v2; (void)v3; (void)tex_slot; (void)tex_gen;
    return 1;
#endif
}

int32_t FLETCH_VK_FN(push_mesh_2d)(
    uint64_t handle,
    const FLETCH_VK_TYPE(Vertex2D) *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return 0;
    if (vert_count == 0u || index_count == 0u) return 1;
    if (index_count < 3u || (index_count % 3u) != 0u) return 0;
    if (verts == NULL || indices == NULL) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost) return 0;
    if (vert_count > (size_t)(UINT32_MAX - win->staged_2d_vcount) ||
        index_count > (size_t)(UINT32_MAX - win->staged_2d_icount)) return 0;
    if (vert_count > SIZE_MAX / sizeof(FLETCH_VK_TYPE(Vertex2D)) ||
        index_count > SIZE_MAX / sizeof(uint32_t)) return 0;
    size_t vbytes = vert_count * sizeof(FLETCH_VK_TYPE(Vertex2D));
    size_t ibytes = index_count * sizeof(uint32_t);
    if (!vk_ensure_2d_ring_space(win, vbytes, ibytes)) return 0;
    FletchVkFrame *f = &win->vk_frames[win->vk_frame_idx];
    FLETCH_VK_TYPE(Vertex2D) *dstV = (FLETCH_VK_TYPE(Vertex2D) *)(f->vb2d_ptr + f->vb2d_off);
    uint32_t *dstI = (uint32_t *)(f->ib2d_ptr + f->ib2d_off);
    uint32_t base = win->staged_2d_vcount;
    uint32_t max_i = 0u;
    for (size_t k = 0u; k < index_count; k++) {
        uint32_t ix = indices[k];
        if (ix > max_i) max_i = ix;
        dstI[k] = base + ix;
    }
    if ((size_t)max_i >= vert_count) return 0;
    if (win->cam2d_active) {
        for (size_t i = 0u; i < vert_count; i++) dstV[i] = vk_apply_cam2d(win, verts[i]);
    } else {
        memcpy(dstV, verts, vbytes);
    }
    if (!vk_append_staged_2d_cmd(win, tex_slot, tex_gen, (uint32_t)index_count)) return 0;
    f->vb2d_off += vbytes;
    f->ib2d_off += ibytes;
    win->staged_2d_vcount = base + (uint32_t)vert_count;
    win->staged_2d_icount += (uint32_t)index_count;
    return 1;
#else
    (void)handle; (void)verts; (void)vert_count; (void)indices; (void)index_count; (void)tex_slot; (void)tex_gen;
    return 1;
#endif
}

int32_t FLETCH_VK_FN(flush_2d)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return 0;
    return vk_flush_2d_internal((FLETCH_VK_WIN *)(uintptr_t)handle) ? 1 : 0;
#else
    (void)handle;
    return 1;
#endif
}

int32_t FLETCH_VK_FN(clear_active)(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_lost) return 0;
    FLETCH_VK_FN(clear_2d)(handle);
    if (win->vk_ready) {
        VkImage img = VK_NULL_HANDLE;
        VkImageLayout *layout = NULL;
        VkFramebuffer fb = VK_NULL_HANDLE;
        uint32_t aw = 0u, ah = 0u;
        int32_t *pend_clear = NULL;
        uint8_t *clr = NULL;
        vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
        if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) return 0;
        vk_end_active_rp(win);
        clr[0] = r; clr[1] = g; clr[2] = b; clr[3] = a;
        *pend_clear = 1;
        return 1;
    }
#endif
    win->clear_rgba[0] = r; win->clear_rgba[1] = g; win->clear_rgba[2] = b; win->clear_rgba[3] = a;
    win->pending_clear = 1;
    return 1;
}

int32_t FLETCH_VK_FN(offscreen_readback)(uint64_t handle, uint8_t *out_rgba, size_t out_len) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || out_rgba == NULL) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (win->vk_rt_depth > 0) return 0;
    uint32_t rw = win->vk_color_w > 0u ? win->vk_color_w : win->width;
    uint32_t rh = win->vk_color_h > 0u ? win->vk_color_h : win->height;
    if (rw == 0u || rh == 0u) return 0;
    uint64_t rpx = (uint64_t)rw * (uint64_t)rh;
    uint64_t rmax_px = (uint64_t)SIZE_MAX / 4u;
    if (rpx > rmax_px) return 0;
    size_t need = (size_t)(rpx * 4u);
    uint64_t lpx = (uint64_t)win->width * (uint64_t)win->height;
    int log_ok = lpx > 0u && lpx <= rmax_px;
    size_t log_need = log_ok ? (size_t)(lpx * 4u) : SIZE_MAX;
    int downsample = (!FLETCH_VK_IS_ANDROID) && log_ok && (rw != win->width || rh != win->height) && out_len < need && out_len >= log_need;
    if (!win->vk_ready || (!downsample && out_len < need)) return 0;
    if (!vk_flush_2d_internal(win)) return 0;
    vk_end_active_rp(win);
    if (!vk_flush_main_clear(win)) return 0;
    VkBuffer dst = VK_NULL_HANDLE;
    VkDeviceMemory dst_mem = VK_NULL_HANDLE;
    if (!vk_create_buffer(win, (VkDeviceSize)need, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &dst, &dst_mem)) return 0;
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) {
        vkFreeMemory(win->vk_dev, dst_mem, NULL);
        vkDestroyBuffer(win->vk_dev, dst, NULL);
        return 0;
    }
    vk_transition_image(cb, win->vk_color_img, win->vk_color_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy region = {
        .bufferOffset = 0u,
        .imageSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
        .imageOffset = { 0, 0, 0 },
        .imageExtent = { rw, rh, 1u },
    };
    vkCmdCopyImageToBuffer(cb, win->vk_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst, 1u, &region);
    vk_transition_image(cb, win->vk_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    win->vk_color_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    win->vk_frame_has_cmds = 1;
    int rb_ok = vk_submit_frame_cb(win, VK_NULL_HANDLE, 0u, VK_NULL_HANDLE, 1);
    if (!rb_ok) {
        vkFreeMemory(win->vk_dev, dst_mem, NULL);
        vkDestroyBuffer(win->vk_dev, dst, NULL);
        return 0;
    }
    void *ptr = NULL;
    if (vkMapMemory(win->vk_dev, dst_mem, 0u, (VkDeviceSize)need, 0u, &ptr) != VK_SUCCESS || ptr == NULL) {
        vkFreeMemory(win->vk_dev, dst_mem, NULL);
        vkDestroyBuffer(win->vk_dev, dst, NULL);
        return 0;
    }
    if (downsample) {
        const uint8_t *src = (const uint8_t *)ptr;
        for (uint32_t y = 0u; y < win->height; y++) {
            uint32_t sy = (uint32_t)(((uint64_t)y * rh) / win->height);
            for (uint32_t x = 0u; x < win->width; x++) {
                uint32_t sx = (uint32_t)(((uint64_t)x * rw) / win->width);
                memcpy(out_rgba + ((size_t)y * win->width + x) * 4u, src + ((size_t)sy * rw + sx) * 4u, 4u);
            }
        }
    } else {
        memcpy(out_rgba, ptr, need);
    }
    vkUnmapMemory(win->vk_dev, dst_mem);
    vkFreeMemory(win->vk_dev, dst_mem, NULL);
    vkDestroyBuffer(win->vk_dev, dst, NULL);
    return 1;
#else
    (void)handle; (void)out_rgba; (void)out_len;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(begin_frame)(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_lost) return 0;
    if (win->frame_open && win->vk_frame_recording && win->vk_frame_has_cmds) {
        if (!vk_flush_2d_internal(win)) return 0;
        if (!vk_submit_frame_cb(win, VK_NULL_HANDLE, 0u, VK_NULL_HANDLE, 0)) return 0;
    }
    uint32_t phys_w = win->width * FLETCH_VK_WL_SCALE(win);
    uint32_t phys_h = win->height * FLETCH_VK_WL_SCALE(win);
    if (win->vk_ready && win->vk_rt_depth == 0 && phys_w > 0u && phys_h > 0u &&
        (win->vk_color_w != phys_w || win->vk_color_h != phys_h)) {
        if (!vk_resize_main_target(win, phys_w, phys_h)) return 0;
    }
    FLETCH_VK_FN(clear_2d)(handle);
#endif
    win->clear_rgba[0] = r; win->clear_rgba[1] = g; win->clear_rgba[2] = b; win->clear_rgba[3] = a;
    win->pending_clear = 1;
    win->frame_open = 1;
    return 1;
}

int32_t FLETCH_VK_FN(submit_batch)(
    uint64_t handle,
    const FLETCH_VK_TYPE(Vertex2D) *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FLETCH_VK_TYPE(DrawCmd) *cmds,
    size_t cmd_count
) {
    if (handle == 0u) return 0;
#if FLETCH_HAVE_VK_RENDER
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (win->vk_lost) return 0;
#endif
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL) return 0;
    if (!fletch_vk_validate_draw_cmds(vert_count, indices, index_count, cmds, cmd_count)) return 0;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_ready) {
        if (vert_count > SIZE_MAX / sizeof(FLETCH_VK_TYPE(Vertex2D))) return 0;
        return vk_submit_common(win, 0, verts, vert_count * sizeof(FLETCH_VK_TYPE(Vertex2D)), indices, index_count, cmds, cmd_count, NULL, 0u, NULL, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, 0u, VK_NULL_HANDLE, 0u);
    }
#endif
    return 1;
}

int32_t FLETCH_VK_FN(submit_batch_3d)(
    uint64_t handle,
    const FLETCH_VK_TYPE(Vertex3D) *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FLETCH_VK_TYPE(DrawCmd) *cmds,
    size_t cmd_count,
    const FLETCH_VK_TYPE(Uniforms3D) *uniforms
) {
    if (handle == 0u) return 0;
#if FLETCH_HAVE_VK_RENDER
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (win->vk_lost) return 0;
#endif
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || uniforms == NULL) return 0;
    if (!fletch_vk_validate_draw_cmds(vert_count, indices, index_count, cmds, cmd_count)) return 0;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_ready) {
        if (vert_count > SIZE_MAX / sizeof(FLETCH_VK_TYPE(Vertex3D))) return 0;
        return vk_submit_common(win, 1, verts, vert_count * sizeof(FLETCH_VK_TYPE(Vertex3D)), indices, index_count, cmds, cmd_count, NULL, 0u, uniforms, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, 0u, VK_NULL_HANDLE, 0u);
    }
#endif
    return 1;
}
int32_t FLETCH_VK_FN(shadow_begin)(
    uint64_t handle,
    uint32_t map_size,
    const FLETCH_VK_TYPE(EnvShadowUniforms) *env
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || env == NULL || map_size < 32u || map_size > 2048u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost) return 0;
    uint32_t max_sh = win->vk_max_img_dim;
    if (win->vk_max_fb_w < max_sh) max_sh = win->vk_max_fb_w;
    if (win->vk_max_fb_h < max_sh) max_sh = win->vk_max_fb_h;
    if (map_size > max_sh) map_size = max_sh;
    if (map_size < 32u) return 0;
    if (win->vk_shadow_img == VK_NULL_HANDLE || win->vk_shadow_w != map_size || win->vk_shadow_h != map_size) {
        win->vk_bound_shadow_view = win->vk_dummy_shadow_view;
        vk_retire_fb_safe(win, win->vk_shadow_fb); win->vk_shadow_fb = VK_NULL_HANDLE;
        vk_retire_img_safe(win, win->vk_shadow_img, win->vk_shadow_view, vk_alloc_dedicated(win->vk_shadow_mem));
        win->vk_shadow_view = VK_NULL_HANDLE; win->vk_shadow_img = VK_NULL_HANDLE; win->vk_shadow_mem = VK_NULL_HANDLE;
        if (!vk_create_image(win, map_size, map_size, VK_FORMAT_D32_SFLOAT,
                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                VK_IMAGE_ASPECT_DEPTH_BIT, &win->vk_shadow_img, &win->vk_shadow_mem, &win->vk_shadow_view)) {
            win->vk_shadow_size = 0u;
            win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
            win->vk_shadow_active = 0;
            win->vk_shadow_pending_clear = 0;
            win->vk_env3d.shadow_params[0] = 0.0f;
            return 0;
        }
        VkFramebufferCreateInfo fbci = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = win->vk_rp_shadow_load,
            .attachmentCount = 1u,
            .pAttachments = &win->vk_shadow_view,
            .width = map_size,
            .height = map_size,
            .layers = 1u,
        };
        if (vkCreateFramebuffer(win->vk_dev, &fbci, NULL, &win->vk_shadow_fb) != VK_SUCCESS) {
            win->vk_shadow_fb = VK_NULL_HANDLE;
            if (win->vk_shadow_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_shadow_view, NULL); win->vk_shadow_view = VK_NULL_HANDLE; }
            if (win->vk_shadow_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_shadow_img, NULL); win->vk_shadow_img = VK_NULL_HANDLE; }
            if (win->vk_shadow_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_shadow_mem, NULL); win->vk_shadow_mem = VK_NULL_HANDLE; }
            win->vk_shadow_size = 0u;
            win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
            win->vk_shadow_active = 0;
            win->vk_shadow_pending_clear = 0;
            win->vk_env3d.shadow_params[0] = 0.0f;
            return 0;
        }
        win->vk_shadow_size = map_size;
        win->vk_shadow_w = map_size;
        win->vk_shadow_h = map_size;
        win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    }
    win->vk_shadow_csm = 0;
    win->vk_shadow_cascade = 0u;
    win->vk_env3d = *env;
    win->vk_env3d.shadow_params[3] = 1.0f / (float)win->vk_shadow_size;
    win->vk_bound_shadow_view = win->vk_dummy_shadow_view;
    if (!vk_flush_2d_internal(win)) return 0;
    vk_end_active_rp(win);
    win->vk_shadow_active = 1;
    win->vk_shadow_pending_clear = 1;
    return 1;
#else
    (void)handle; (void)map_size; (void)env;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(shadow_end)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready) return 0;
    if (win->vk_shadow_img != VK_NULL_HANDLE && win->vk_shadow_fb != VK_NULL_HANDLE) {
        VkCommandBuffer cb = vk_ensure_frame_cb(win);
        if (cb == VK_NULL_HANDLE) {
            win->vk_bound_shadow_view = win->vk_dummy_shadow_view;
            win->vk_env3d.shadow_params[0] = 0.0f;
            win->vk_shadow_active = 0;
            return 0;
        }
        vk_end_active_rp(win);
        int did_clear = 0;
        VkImageLayout sh_src_layout = win->vk_shadow_layout;
        if (win->vk_shadow_pending_clear || sh_src_layout == VK_IMAGE_LAYOUT_UNDEFINED) {
            VkClearValue cv;
            cv.depthStencil.depth = 1.0f;
            cv.depthStencil.stencil = 0u;
            VkRenderPassBeginInfo rpbi = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = win->vk_rp_shadow_clear,
                .framebuffer = win->vk_shadow_fb,
                .renderArea = { .offset = { 0, 0 }, .extent = { win->vk_shadow_w ? win->vk_shadow_w : win->vk_shadow_size, win->vk_shadow_h ? win->vk_shadow_h : win->vk_shadow_size } },
                .clearValueCount = 1u,
                .pClearValues = &cv,
            };
            vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdEndRenderPass(cb);
            sh_src_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            did_clear = 1;
        }
        vk_transition_image_ex(cb, win->vk_shadow_img, VK_IMAGE_ASPECT_DEPTH_BIT, 0u, 1u,
            sh_src_layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (did_clear) win->vk_shadow_pending_clear = 0;
        win->vk_shadow_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        win->vk_bound_shadow_view = win->vk_shadow_view;
        win->vk_frame_has_cmds = 1;
        win->vk_shadow_active = 0;
    }
    win->vk_shadow_active = 0;
    return 1;
#else
    (void)handle;
    return 0;
#endif
}

void FLETCH_VK_FN(shadow_clear)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    win->vk_shadow_active = 0;
    win->vk_shadow_pending_clear = 0;
    win->vk_shadow_csm = 0;
    win->vk_shadow_cascade = 0u;
    win->vk_env3d.shadow_params[0] = 0.0f;
    win->vk_ext3d.csm_params[0] = 0.0f;
    win->vk_ext3d.csm_params[2] = 0.0f;
    if (win->vk_ready && win->vk_dummy_shadow_view != VK_NULL_HANDLE) {
        win->vk_bound_shadow_view = win->vk_dummy_shadow_view;
    }
#else
    (void)handle;
#endif
}

void FLETCH_VK_FN(set_env_3d)(uint64_t handle, const FLETCH_VK_TYPE(EnvShadowUniforms) *env) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || env == NULL) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    win->vk_env3d = *env;
    if (win->vk_shadow_size >= 32u && win->vk_env3d.shadow_params[0] > 0.5f) {
        win->vk_env3d.shadow_params[3] = 1.0f / (float)win->vk_shadow_size;
    }
#else
    (void)handle; (void)env;
#endif
}

void FLETCH_VK_FN(set_ext_3d)(uint64_t handle, const FLETCH_VK_TYPE(Ext3DUniforms) *ext) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || ext == NULL) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    win->vk_ext3d = *ext;
#else
    (void)handle; (void)ext;
#endif
}

int32_t FLETCH_VK_FN(begin_shadow_cascade_3d)(
    uint64_t handle,
    uint32_t cascade,
    uint32_t map_size,
    const FLETCH_VK_TYPE(EnvShadowUniforms) *env
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || env == NULL || map_size < 32u || map_size > 2048u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost) return 0;
    uint32_t max_w = win->vk_max_img_dim < win->vk_max_fb_w ? win->vk_max_img_dim : win->vk_max_fb_w;
    uint32_t max_h = win->vk_max_img_dim < win->vk_max_fb_h ? win->vk_max_img_dim : win->vk_max_fb_h;
    if (map_size > max_h) map_size = max_h;
    if (map_size > max_w / 2u) map_size = max_w / 2u;
    if (map_size < 32u) return 0;
    uint32_t aw = map_size * 2u;
    if (win->vk_shadow_img == VK_NULL_HANDLE || win->vk_shadow_w != aw || win->vk_shadow_h != map_size) {
        win->vk_bound_shadow_view = win->vk_dummy_shadow_view;
        vk_retire_fb_safe(win, win->vk_shadow_fb); win->vk_shadow_fb = VK_NULL_HANDLE;
        vk_retire_img_safe(win, win->vk_shadow_img, win->vk_shadow_view, vk_alloc_dedicated(win->vk_shadow_mem));
        win->vk_shadow_view = VK_NULL_HANDLE; win->vk_shadow_img = VK_NULL_HANDLE; win->vk_shadow_mem = VK_NULL_HANDLE;
        if (!vk_create_image(win, aw, map_size, VK_FORMAT_D32_SFLOAT,
                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                VK_IMAGE_ASPECT_DEPTH_BIT, &win->vk_shadow_img, &win->vk_shadow_mem, &win->vk_shadow_view)) {
            win->vk_shadow_size = 0u; win->vk_shadow_w = 0u; win->vk_shadow_h = 0u;
            win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
            win->vk_shadow_active = 0; win->vk_shadow_csm = 0; win->vk_env3d.shadow_params[0] = 0.0f;
            return 0;
        }
        VkFramebufferCreateInfo fbci = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = win->vk_rp_shadow_load,
            .attachmentCount = 1u,
            .pAttachments = &win->vk_shadow_view,
            .width = aw, .height = map_size, .layers = 1u,
        };
        if (vkCreateFramebuffer(win->vk_dev, &fbci, NULL, &win->vk_shadow_fb) != VK_SUCCESS) {
            win->vk_shadow_fb = VK_NULL_HANDLE;
            if (win->vk_shadow_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_shadow_view, NULL); win->vk_shadow_view = VK_NULL_HANDLE; }
            if (win->vk_shadow_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_shadow_img, NULL); win->vk_shadow_img = VK_NULL_HANDLE; }
            if (win->vk_shadow_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_shadow_mem, NULL); win->vk_shadow_mem = VK_NULL_HANDLE; }
            win->vk_shadow_size = 0u; win->vk_shadow_w = 0u; win->vk_shadow_h = 0u;
            win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
            win->vk_shadow_active = 0; win->vk_shadow_csm = 0; win->vk_env3d.shadow_params[0] = 0.0f;
            return 0;
        }
        win->vk_shadow_size = map_size;
        win->vk_shadow_w = aw;
        win->vk_shadow_h = map_size;
        win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
        win->vk_shadow_pending_clear = 1;
    } else if (cascade == 0u) {
        win->vk_shadow_pending_clear = 1;
    }
    if (cascade == 0u) {
        win->vk_env3d = *env;
        win->vk_env3d.shadow_params[3] = 1.0f / (float)win->vk_shadow_size;
        win->vk_shadow_cascade = 0u;
    } else {
        win->vk_shadow_vp1 = *env;
        win->vk_shadow_cascade = 1u;
    }
    if (!vk_flush_2d_internal(win)) return 0;
    vk_end_active_rp(win);
    win->vk_shadow_csm = 1;
    win->vk_bound_shadow_view = win->vk_dummy_shadow_view;
    win->vk_shadow_active = 1;
    return 1;
#else
    (void)handle; (void)cascade; (void)map_size; (void)env;
    return 0;
#endif
}

#if FLETCH_HAVE_VK_RENDER
static VkShaderModule vk_compile_glsl_bytes(FLETCH_VK_WIN *win, shaderc_compiler_t comp, const uint8_t *src, size_t len, shaderc_shader_kind kind) {
    return vk_compile_glsl_cached(win, comp, (const char *)src, len, kind, "fletch3d.glsl");
}
#endif

uint64_t FLETCH_VK_FN(shader3d_create)(
    uint64_t handle,
    const uint8_t *vs_src,
    size_t vs_len,
    const uint8_t *vsi_src,
    size_t vsi_len,
    const uint8_t *fs_src,
    size_t fs_len
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || vs_src == NULL || vs_len == 0u || vsi_src == NULL || vsi_len == 0u || fs_src == NULL || fs_len == 0u) return 0u;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_shaderc == NULL) return 0u;
    VkShaderModule m_vs = vk_compile_glsl_bytes(win, win->vk_shaderc, vs_src, vs_len, shaderc_glsl_vertex_shader);
    VkShaderModule m_vsi = vk_compile_glsl_bytes(win, win->vk_shaderc, vsi_src, vsi_len, shaderc_glsl_vertex_shader);
    VkShaderModule m_vsi_skin = VK_NULL_HANDLE;
    if (vk_bytes_contains(vsi_src, vsi_len, "FLETCH_SKINNED")) {
        size_t off = 0u;
        if (vsi_len >= 3u && vsi_src[0] == 0xEFu && vsi_src[1] == 0xBBu && vsi_src[2] == 0xBFu) off = 3u;
        while (off < vsi_len && (vsi_src[off] == ' ' || vsi_src[off] == '\t' || vsi_src[off] == '\r' || vsi_src[off] == '\n')) off++;
        size_t hdr_len = 0u;
        if (vsi_len - off >= 13u && memcmp(vsi_src + off, "#version 450\n", 13u) == 0) hdr_len = 13u;
        else if (vsi_len - off >= 14u && memcmp(vsi_src + off, "#version 450\r\n", 14u) == 0) hdr_len = 14u;
        if (hdr_len > 0u) {
            static const char kDef[] = "#version 450\n#define FLETCH_SKINNED 1\n";
            size_t tail_off = off + hdr_len;
            size_t slen = (sizeof(kDef) - 1u) + (vsi_len - tail_off);
            uint8_t *ssrc = malloc(slen);
            if (ssrc != NULL) {
                memcpy(ssrc, kDef, sizeof(kDef) - 1u);
                memcpy(ssrc + (sizeof(kDef) - 1u), vsi_src + tail_off, vsi_len - tail_off);
                m_vsi_skin = vk_compile_glsl_bytes(win, win->vk_shaderc, ssrc, slen, shaderc_glsl_vertex_shader);
                free(ssrc);
            }
        }
    }
    VkShaderModule m_fs = vk_compile_glsl_bytes(win, win->vk_shaderc, fs_src, fs_len, shaderc_glsl_fragment_shader);
    if (m_vs == VK_NULL_HANDLE || m_vsi == VK_NULL_HANDLE || m_fs == VK_NULL_HANDLE) {
        if (m_vs != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, m_vs, NULL);
        if (m_vsi != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, m_vsi, NULL);
        if (m_vsi_skin != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, m_vsi_skin, NULL);
        if (m_fs != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, m_fs, NULL);
        return 0u;
    }
    FletchVkShader3DSlot ns;
    memset(&ns, 0, sizeof(ns));
    int uses_tang = vk_bytes_contains(vs_src, vs_len, "layout(location=9) in vec4 a_tang");
    ns.uses_tangent = uses_tang ? 1u : 0u;
    // Compile custom 3D pipelines lazily on first draw instead of stalling shader3d_create with 34 eager PSO builds.
    uint32_t slot = 0u, gen = 1u;
    if (win->vk_sh3d_free_len > 0u) {
        slot = win->vk_sh3d_free[--win->vk_sh3d_free_len];
        gen = win->vk_shaders_3d[slot].gen;
    } else {
        if (win->vk_sh3d_len >= win->vk_sh3d_cap) {
            size_t nc = win->vk_sh3d_cap == 0u ? 16u : win->vk_sh3d_cap * 2u;
            FletchVkShader3DSlot *next = realloc(win->vk_shaders_3d, nc * sizeof(FletchVkShader3DSlot));
            if (next == NULL) {
                vkDestroyShaderModule(win->vk_dev, m_vs, NULL);
                vkDestroyShaderModule(win->vk_dev, m_vsi, NULL);
                if (m_vsi_skin != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, m_vsi_skin, NULL);
                vkDestroyShaderModule(win->vk_dev, m_fs, NULL);
                return 0u;
            }
            win->vk_shaders_3d = next;
            win->vk_sh3d_cap = nc;
        }
        slot = (uint32_t)win->vk_sh3d_len++;
        gen = 1u;
    }
    ns.vs_mod = m_vs;
    ns.vsi_mod = m_vsi;
    ns.vsi_skin_mod = m_vsi_skin;
    ns.fs_mod = m_fs;
    ns.gen = gen;
    ns.alive = 1u;
    win->vk_shaders_3d[slot] = ns;
    return ((uint64_t)gen << 32) | (uint64_t)slot;
#else
    (void)handle; (void)vs_src; (void)vs_len; (void)vsi_src; (void)vsi_len; (void)fs_src; (void)fs_len;
    return 0u;
#endif
}

int32_t FLETCH_VK_FN(shader3d_destroy)(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || (size_t)slot >= win->vk_sh3d_len) return 0;
    FletchVkShader3DSlot *cs = &win->vk_shaders_3d[slot];
    if (!cs->alive || cs->gen != gen) return 0;
    for (int b = 0; b < 4; b++) {
        vk_retire_pipe_safe(win, cs->pipes[b]); cs->pipes[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_inst[b]); cs->pipes_inst[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_skin_inst[b]); cs->pipes_skin_inst[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_msaa[b]); cs->pipes_msaa[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_inst_msaa[b]); cs->pipes_inst_msaa[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_skin_inst_msaa[b]); cs->pipes_skin_inst_msaa[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_hdr[b]); cs->pipes_hdr[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_inst_hdr[b]); cs->pipes_inst_hdr[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_skin_inst_hdr[b]); cs->pipes_skin_inst_hdr[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_msaa_hdr[b]); cs->pipes_msaa_hdr[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_inst_msaa_hdr[b]); cs->pipes_inst_msaa_hdr[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, cs->pipes_skin_inst_msaa_hdr[b]); cs->pipes_skin_inst_msaa_hdr[b] = VK_NULL_HANDLE;
    }
    vk_retire_pipe_safe(win, cs->pipe_shadow); cs->pipe_shadow = VK_NULL_HANDLE;
    vk_retire_pipe_safe(win, cs->pipe_shadow_inst); cs->pipe_shadow_inst = VK_NULL_HANDLE;
    vk_retire_pipe_safe(win, cs->pipe_shadow_skin_inst); cs->pipe_shadow_skin_inst = VK_NULL_HANDLE;
    for (size_t idx = 0u; idx < win->vk_dyn_pipes_cap; idx++) {
        if (win->vk_dyn_pipes[idx].state == 1u && win->vk_dyn_pipes[idx].key.sh_slot == slot && win->vk_dyn_pipes[idx].key.sh_gen == gen) {
            vk_retire_pipe_safe(win, win->vk_dyn_pipes[idx].pipe);
            win->vk_dyn_pipes[idx].state = 2u;
            win->vk_dyn_pipes[idx].pipe = VK_NULL_HANDLE;
            if (win->vk_dyn_pipes_len > 0u) win->vk_dyn_pipes_len--;
            win->vk_dyn_pipes_tomb++;
        }
    }
    vk_retire_sh_mod_safe(win, cs->vs_mod); cs->vs_mod = VK_NULL_HANDLE;
    vk_retire_sh_mod_safe(win, cs->vsi_mod); cs->vsi_mod = VK_NULL_HANDLE;
    vk_retire_sh_mod_safe(win, cs->vsi_skin_mod); cs->vsi_skin_mod = VK_NULL_HANDLE;
    vk_retire_sh_mod_safe(win, cs->fs_mod); cs->fs_mod = VK_NULL_HANDLE;
    cs->alive = 0u;
    cs->gen = (cs->gen == UINT32_MAX) ? 1u : (cs->gen + 1u);
    if (win->vk_c3d_active && win->vk_c3d_slot == slot && win->vk_c3d_gen == gen) win->vk_c3d_active = 0;
    if (win->vk_sh3d_free_len >= win->vk_sh3d_free_cap) {
        size_t nc = win->vk_sh3d_free_cap == 0u ? 16u : win->vk_sh3d_free_cap * 2u;
        uint32_t *next = realloc(win->vk_sh3d_free, nc * sizeof(uint32_t));
        if (next == NULL) return 1;
        win->vk_sh3d_free = next; win->vk_sh3d_free_cap = nc;
    }
    win->vk_sh3d_free[win->vk_sh3d_free_len++] = slot;
    return 1;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(set_custom_shader_3d)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t aux_tex_slot,
    uint32_t aux_tex_gen,
    const FLETCH_VK_TYPE(Shader3DScene) *scene,
    const uint8_t *params_ptr,
    size_t params_len
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u || scene == NULL) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || (size_t)slot >= win->vk_sh3d_len) return 0;
    if (!win->vk_shaders_3d[slot].alive || win->vk_shaders_3d[slot].gen != gen) return 0;
    win->vk_c3d_active = 1;
    win->vk_c3d_slot = slot;
    win->vk_c3d_gen = gen;
    win->vk_c3d_aux_slot[0] = aux_tex_slot;
    win->vk_c3d_aux_gen[0] = aux_tex_gen;
    win->vk_c3d_scene = *scene;
    memset(win->vk_c3d_params, 0, sizeof(win->vk_c3d_params));
    if (params_ptr != NULL && params_len > 0u) {
        size_t cp = params_len < 1024u ? params_len : 1024u;
        memcpy(win->vk_c3d_params, params_ptr, cp);
    }
    return 1;
#else
    (void)handle; (void)slot; (void)gen; (void)aux_tex_slot; (void)aux_tex_gen; (void)scene; (void)params_ptr; (void)params_len;
    return 0;
#endif
}

void FLETCH_VK_FN(set_shader_aux_texture)(uint64_t handle, uint32_t slot_idx, uint32_t tex_slot, uint32_t tex_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || slot_idx >= 4u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    win->vk_c2d_aux_slot[slot_idx] = tex_slot;
    win->vk_c2d_aux_gen[slot_idx] = tex_gen;
#else
    (void)handle; (void)slot_idx; (void)tex_slot; (void)tex_gen;
#endif
}

void FLETCH_VK_FN(clear_shader_aux_textures)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    for (uint32_t i = 0u; i < 4u; i++) {
        win->vk_c2d_aux_slot[i] = 0u;
        win->vk_c2d_aux_gen[i] = 0u;
    }
#else
    (void)handle;
#endif
}

void FLETCH_VK_FN(set_custom_shader_3d_slot)(uint64_t handle, uint32_t slot_idx, uint32_t tex_slot, uint32_t tex_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (slot_idx < 8u) {
        win->vk_c3d_aux_slot[slot_idx] = tex_slot;
        win->vk_c3d_aux_gen[slot_idx] = tex_gen;
    } else if (slot_idx == 8u) {
        win->vk_c3d_depth_slot = tex_slot;
        win->vk_c3d_depth_gen = tex_gen;
    }
#else
    (void)handle; (void)slot_idx; (void)tex_slot; (void)tex_gen;
#endif
}

void FLETCH_VK_FN(clear_custom_shader_3d)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    win->vk_c3d_active = 0;
#else
    (void)handle;
#endif
}

void FLETCH_VK_FN(set_material_maps)(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    win->pbr_normal_slot = normal_slot;
    win->pbr_normal_gen = normal_gen;
    win->pbr_mr_slot = mr_slot;
    win->pbr_mr_gen = mr_gen;
    win->pbr_em_slot = em_slot;
    win->pbr_em_gen = em_gen;
#else
    (void)handle; (void)normal_slot; (void)normal_gen; (void)mr_slot; (void)mr_gen; (void)em_slot; (void)em_gen;
#endif
}

void FLETCH_VK_FN(set_env_map_3d)(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (gen != 0u && (slot >= win->vk_tex_len || !win->vk_tex[slot].alive || win->vk_tex[slot].gen != gen || win->vk_tex[slot].is_depth)) {
        win->env_map_slot = 0u;
        win->env_map_gen = 0u;
        return;
    }
    win->env_map_slot = slot;
    win->env_map_gen = gen;
#else
    (void)handle; (void)slot; (void)gen;
#endif
}

int32_t FLETCH_VK_FN(draw_skybox_3d)(
    uint64_t handle,
    const FLETCH_VK_TYPE(SkyboxUniforms) *sky_u,
    const FLETCH_VK_TYPE(EnvShadowUniforms) *env
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || sky_u == NULL || env == NULL) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_shadow_active) return 0;
    VkImage img = VK_NULL_HANDLE;
    VkImageLayout *layout = NULL;
    VkFramebuffer fb = VK_NULL_HANDLE;
    uint32_t aw = 0u, ah = 0u;
    int32_t *pend_clear = NULL;
    uint8_t *clr = NULL;
    vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
    if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) return 0;
    int is_hdr = vk_active_is_hdr(win);
    FLETCH_VK_TYPE(SkyboxUniforms) sky_copy = *sky_u;
    sky_copy.cam_pos[3] = is_hdr ? 2.0f : 1.0f;
    if (!vk_flush_2d_internal(win)) return 0;
    if (!vk_arena_ensure_cap(win, 8192u) || !vk_inst_ensure_buf(win, sizeof(FLETCH_VK_TYPE(Instance3D)))) return 0;
    VkBuffer sky_buf = VK_NULL_HANDLE;
    VkDeviceSize env_off = 0u, sky_off = 0u, ext_off = 0u;
    void *sky_ptr = NULL;
    if (!vk_arena_alloc(win, 1024u, win->vk_ubo_align, &sky_buf, &sky_off, &sky_ptr) ||
        !vk_arena_upload_env(win, env, &env_off) ||
        !vk_arena_upload_ext(win, &win->vk_ext3d, &ext_off)) return 0;
    memset(sky_ptr, 0, 1024u);
    memcpy(sky_ptr, &sky_copy, sizeof(FLETCH_VK_TYPE(SkyboxUniforms)));
    VkImageView av_hi[5] = { win->vk_white.view, win->vk_white.view, win->vk_white.view, win->vk_white.view, win->vk_white.view };
    VkSampler as_hi[5] = { win->vk_samplers[0], win->vk_samplers[0], win->vk_samplers[0], win->vk_samplers[0], win->vk_samplers[0] };
    VkDescriptorSet env_ds = VK_NULL_HANDLE;
    if (!vk_get_cached_env_desc(win, win->vk_dummy_shadow_view,
            win->vk_white.view, win->vk_samplers[0], win->vk_white.view, win->vk_samplers[0], win->vk_white.view, win->vk_samplers[0],
            av_hi, as_hi, win->vk_dummy_shadow_view, win->vk_white.view, &env_ds)) return 0;
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) return 0;
    int is_msaa = (vk_active_msaa(win) > 1u);
    if (!vk_begin_color_rp(win, cb, img, layout, fb, aw, ah, pend_clear, clr, is_msaa, is_hdr)) return 0;
    VkPipeline sky_pipe = is_hdr
        ? (is_msaa ? win->vk_pipe_sky_msaa_hdr : win->vk_pipe_sky_hdr)
        : (is_msaa ? win->vk_pipe_sky_msaa : win->vk_pipe_sky);
    vk_cmd_bind_pipe(win, cb, sky_pipe, win->vk_pipe_layout_3d);
    VkViewport vp = { .x = 0.0f, .y = 0.0f, .width = (float)aw, .height = (float)ah, .minDepth = 0.0f, .maxDepth = 1.0f };
    int64_t sx0 = 0, sy0 = 0, sx1 = (int64_t)aw, sy1 = (int64_t)ah;
    if (win->scissor_enabled) {
        double scx = (win->vk_rt_depth == 0 && win->width > 0u) ? ((double)aw / (double)win->width) : 1.0;
        double scy = (win->vk_rt_depth == 0 && win->height > 0u) ? ((double)ah / (double)win->height) : 1.0;
        int64_t rx0 = (int64_t)floor((double)win->scissor_x * scx);
        int64_t ry0 = (int64_t)floor((double)win->scissor_y * scy);
        int64_t rx1 = (int64_t)ceil(((double)win->scissor_x + (double)win->scissor_w) * scx);
        int64_t ry1 = (int64_t)ceil(((double)win->scissor_y + (double)win->scissor_h) * scy);
        if (rx0 > sx0) sx0 = rx0;
        if (ry0 > sy0) sy0 = ry0;
        if (rx1 < sx1) sx1 = rx1;
        if (ry1 < sy1) sy1 = ry1;
    }
    VkRect2D sc = {
        .offset = { (int32_t)sx0, (int32_t)sy0 },
        .extent = { (sx1 > sx0) ? (uint32_t)(sx1 - sx0) : 0u, (sy1 > sy0) ? (uint32_t)(sy1 - sy0) : 0u },
    };
    vk_cmd_set_vp(win, cb, vp);
    vk_cmd_set_sc(win, cb, sc);
    const uint32_t d0 = 0u;
    uint32_t d1[5] = { (uint32_t)env_off, 0u, (uint32_t)sky_off, (uint32_t)ext_off, 0u };
    vk_cmd_bind_ds0(win, cb, win->vk_pipe_layout_3d, win->vk_white.desc, 1u, &d0);
    vk_cmd_bind_ds1(win, cb, win->vk_pipe_layout_3d, env_ds, d1);
    if (sc.extent.width > 0u && sc.extent.height > 0u) vkCmdDraw(cb, 3u, 1u, 0u, 0u);
    return 1;
#else
    (void)handle; (void)sky_u; (void)env;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(submit_batch_3d_inst)(
    uint64_t handle,
    const FLETCH_VK_TYPE(Vertex3D) *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FLETCH_VK_TYPE(DrawCmd) *cmds,
    size_t cmd_count,
    const FLETCH_VK_TYPE(Instance3D) *instances,
    size_t instance_count,
    const FLETCH_VK_TYPE(Uniforms3D) *uniforms
) {
    if (handle == 0u) return 0;
#if FLETCH_HAVE_VK_RENDER
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (win->vk_lost) return 0;
#endif
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u || instance_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || instances == NULL || uniforms == NULL) return 0;
    if (!fletch_vk_validate_draw_cmds(vert_count, indices, index_count, cmds, cmd_count)) return 0;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_ready) {
        if (vert_count > SIZE_MAX / sizeof(FLETCH_VK_TYPE(Vertex3D))) return 0;
        return vk_submit_common(win, 1, verts, vert_count * sizeof(FLETCH_VK_TYPE(Vertex3D)), indices, index_count, cmds, cmd_count, instances, instance_count, uniforms, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, 0u, VK_NULL_HANDLE, 0u);
    }
#endif
    return 1;
}

uint64_t FLETCH_VK_FN(mesh_create)(
    uint64_t handle,
    const FLETCH_VK_TYPE(Vertex3D) *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || verts == NULL || indices == NULL) return 0u;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0u;
    if (vert_count > SIZE_MAX / sizeof(FLETCH_VK_TYPE(Vertex3D)) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0u;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0u;
    }
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost) return 0u;
    size_t vbytes = vert_count * sizeof(FLETCH_VK_TYPE(Vertex3D));
    size_t ibytes = index_count * sizeof(uint32_t);
    VkBuffer vbuf = VK_NULL_HANDLE, ibuf = VK_NULL_HANDLE;
    FletchVkAlloc valloc, ialloc;
    memset(&valloc, 0, sizeof(valloc));
    memset(&ialloc, 0, sizeof(ialloc));
    VkMemoryPropertyFlags hv_flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    int staged_ok = 0;
    if (vk_create_buffer_suballoc(win, (VkDeviceSize)vbytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &vbuf, &valloc)) {
        if (vk_create_buffer_suballoc(win, (VkDeviceSize)ibytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &ibuf, &ialloc)) {
            VkBuffer sv = VK_NULL_HANDLE, si = VK_NULL_HANDLE;
            VkDeviceSize svo = 0u, sio = 0u;
            void *svp = NULL, *sip = NULL;
            if (vk_arena_ensure_cap(win, (VkDeviceSize)(vbytes + ibytes + 2u * vk_max_align(16u, win->vk_copy_align))) &&
                vk_arena_alloc(win, (VkDeviceSize)vbytes, win->vk_copy_align, &sv, &svo, &svp) &&
                vk_arena_alloc(win, (VkDeviceSize)ibytes, win->vk_copy_align, &si, &sio, &sip)) {
                memcpy(svp, verts, vbytes);
                memcpy(sip, indices, ibytes);
                vk_end_active_rp(win);
                VkCommandBuffer cb = vk_ensure_frame_cb(win);
                if (cb != VK_NULL_HANDLE) {
                    VkBufferCopy vcp = { .srcOffset = svo, .dstOffset = 0u, .size = (VkDeviceSize)vbytes };
                    VkBufferCopy icp = { .srcOffset = sio, .dstOffset = 0u, .size = (VkDeviceSize)ibytes };
                    vkCmdCopyBuffer(cb, sv, vbuf, 1u, &vcp);
                    vkCmdCopyBuffer(cb, si, ibuf, 1u, &icp);
                    VkMemoryBarrier mb = {
                        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
                        .dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT,
                    };
                    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT,
                        VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
                    win->vk_frame_has_cmds = 1;
                    staged_ok = 1;
                }
            }
            if (!staged_ok) {
                vkDestroyBuffer(win->vk_dev, ibuf, NULL); vk_free_alloc(win, ialloc); ibuf = VK_NULL_HANDLE; memset(&ialloc, 0, sizeof(ialloc));
            }
        }
        if (!staged_ok) {
            vkDestroyBuffer(win->vk_dev, vbuf, NULL); vk_free_alloc(win, valloc); vbuf = VK_NULL_HANDLE; memset(&valloc, 0, sizeof(valloc));
        }
    }
    if (!staged_ok) {
        if (!vk_create_buffer_suballoc(win, (VkDeviceSize)vbytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, hv_flags, &vbuf, &valloc)) return 0u;
        if (!vk_write_alloc(win, valloc, verts, vbytes)) {
            vkDestroyBuffer(win->vk_dev, vbuf, NULL); vk_free_alloc(win, valloc); return 0u;
        }
        if (!vk_create_buffer_suballoc(win, (VkDeviceSize)ibytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, hv_flags, &ibuf, &ialloc)) {
            vkDestroyBuffer(win->vk_dev, vbuf, NULL); vk_free_alloc(win, valloc); return 0u;
        }
        if (!vk_write_alloc(win, ialloc, indices, ibytes)) {
            vkDestroyBuffer(win->vk_dev, ibuf, NULL); vk_free_alloc(win, ialloc);
            vkDestroyBuffer(win->vk_dev, vbuf, NULL); vk_free_alloc(win, valloc); return 0u;
        }
    }
    uint32_t slot = 0u;
    if (win->vk_mesh_free_len > 0u) {
        slot = win->vk_mesh_free[--win->vk_mesh_free_len];
    } else {
        if (win->vk_mesh_len >= UINT32_MAX) {
            vkDestroyBuffer(win->vk_dev, ibuf, NULL);
            vk_free_alloc(win, ialloc);
            vkDestroyBuffer(win->vk_dev, vbuf, NULL);
            vk_free_alloc(win, valloc);
            return 0u;
        }
        if (win->vk_mesh_len == win->vk_mesh_cap) {
            if (win->vk_mesh_cap > SIZE_MAX / 2u) {
                vkDestroyBuffer(win->vk_dev, ibuf, NULL);
                vk_free_alloc(win, ialloc);
                vkDestroyBuffer(win->vk_dev, vbuf, NULL);
                vk_free_alloc(win, valloc);
                return 0u;
            }
            size_t nc = win->vk_mesh_cap == 0u ? 16u : win->vk_mesh_cap * 2u;
            if (nc > SIZE_MAX / sizeof(FletchVkMeshSlot)) {
                vkDestroyBuffer(win->vk_dev, ibuf, NULL);
                vk_free_alloc(win, ialloc);
                vkDestroyBuffer(win->vk_dev, vbuf, NULL);
                vk_free_alloc(win, valloc);
                return 0u;
            }
            FletchVkMeshSlot *nm = realloc(win->vk_meshes, nc * sizeof(FletchVkMeshSlot));
            if (nm == NULL) {
                vkDestroyBuffer(win->vk_dev, ibuf, NULL);
                vk_free_alloc(win, ialloc);
                vkDestroyBuffer(win->vk_dev, vbuf, NULL);
                vk_free_alloc(win, valloc);
                return 0u;
            }
            memset(nm + win->vk_mesh_cap, 0, (nc - win->vk_mesh_cap) * sizeof(FletchVkMeshSlot));
            win->vk_meshes = nm;
            win->vk_mesh_cap = nc;
        }
        slot = (uint32_t)win->vk_mesh_len++;
        win->vk_meshes[slot].gen = 1u;
    }
    FletchVkMeshSlot *ms = &win->vk_meshes[slot];
    if (ms->gen == 0u) ms->gen = 1u;
    ms->vbuf = vbuf;
    ms->valloc = valloc;
    ms->ibuf = ibuf;
    ms->ialloc = ialloc;
    ms->vbuf_cap = vbytes;
    ms->ibuf_cap = ibytes;
    ms->sbuf = VK_NULL_HANDLE;
    memset(&ms->salloc, 0, sizeof(ms->salloc));
    ms->sbuf_cap = 0u;
    ms->skin_count = 0u;
    ms->is_dynamic = 0u;
    memset(ms->dyn_vbuf, 0, sizeof(ms->dyn_vbuf));
    memset(ms->dyn_valloc, 0, sizeof(ms->dyn_valloc));
    memset(ms->dyn_vcap, 0, sizeof(ms->dyn_vcap));
    memset(ms->dyn_ibuf, 0, sizeof(ms->dyn_ibuf));
    memset(ms->dyn_ialloc, 0, sizeof(ms->dyn_ialloc));
    memset(ms->dyn_icap, 0, sizeof(ms->dyn_icap));
    memset(ms->dyn_drawn_frame, 0, sizeof(ms->dyn_drawn_frame));
    ms->active_dyn_slot = 0u;
    ms->vert_count = (uint32_t)vert_count;
    ms->index_count = (uint32_t)index_count;
    ms->alive = 1u;
    return (uint64_t)slot | ((uint64_t)ms->gen << 32u);
#else
    (void)handle; (void)verts; (void)vert_count; (void)indices; (void)index_count;
    return 0u;
#endif
}

int32_t FLETCH_VK_FN(mesh_update)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const FLETCH_VK_TYPE(Vertex3D) *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u || verts == NULL || indices == NULL) return 0;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0;
    if (vert_count > SIZE_MAX / sizeof(FLETCH_VK_TYPE(Vertex3D)) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0;
    }
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost || slot >= win->vk_mesh_len) return 0;
    FletchVkMeshSlot *ms = &win->vk_meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    size_t vbytes = vert_count * sizeof(FLETCH_VK_TYPE(Vertex3D));
    size_t ibytes = index_count * sizeof(uint32_t);
    VkMemoryPropertyFlags mflags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    uint32_t fi = win->vk_frame_idx % FLETCH_VK_FRAMES_IN_FLIGHT;
    if (!win->vk_frame_recording) {
        if (!vk_wait_frame_fence(win, fi)) return 0;
    }
    uint64_t cur_seq = win->vk_submit_seq + 1u;
    uint32_t chosen = FLETCH_VK_FRAMES_IN_FLIGHT;
    uint32_t free_fallback = FLETCH_VK_FRAMES_IN_FLIGHT;
    for (uint32_t k = 0u; k < FLETCH_VK_FRAMES_IN_FLIGHT; k++) {
        uint32_t cand = (fi + k) % FLETCH_VK_FRAMES_IN_FLIGHT;
        uint64_t dseq = ms->dyn_drawn_frame[cand];
        int in_flight = 0;
        if (dseq != 0u) {
            if (dseq == cur_seq) {
                in_flight = 1;
            } else {
                for (uint32_t j = 0u; j < FLETCH_VK_FRAMES_IN_FLIGHT; j++) {
                    if (win->vk_frames[j].submitted_seq == dseq && win->vk_frames[j].fence != VK_NULL_HANDLE) {
                        VkResult fs = vkGetFenceStatus(win->vk_dev, win->vk_frames[j].fence);
                        if (fs == VK_NOT_READY) {
                            in_flight = 1;
                        } else if (fs == VK_ERROR_DEVICE_LOST) {
                            win->vk_ready = 0;
                            win->vk_lost = 1;
                            return 0;
                        }
                        break;
                    }
                }
            }
        }
        if (!in_flight) {
            if (free_fallback == FLETCH_VK_FRAMES_IN_FLIGHT) free_fallback = cand;
            if (ms->dyn_vbuf[cand] != VK_NULL_HANDLE && vbytes <= ms->dyn_vcap[cand] &&
                ms->dyn_ibuf[cand] != VK_NULL_HANDLE && ibytes <= ms->dyn_icap[cand]) {
                chosen = cand;
                break;
            }
        }
    }
    int force_alloc = 0;
    if (chosen == FLETCH_VK_FRAMES_IN_FLIGHT) {
        if (free_fallback != FLETCH_VK_FRAMES_IN_FLIGHT) {
            chosen = free_fallback;
        } else {
            chosen = (ms->active_dyn_slot + 1u) % FLETCH_VK_FRAMES_IN_FLIGHT;
            force_alloc = 1;
        }
    }
    int need_new_v = (force_alloc || ms->dyn_vbuf[chosen] == VK_NULL_HANDLE || vbytes > ms->dyn_vcap[chosen]);
    int need_new_i = (force_alloc || ms->dyn_ibuf[chosen] == VK_NULL_HANDLE || ibytes > ms->dyn_icap[chosen]);
    VkBuffer nb_v = VK_NULL_HANDLE, nb_i = VK_NULL_HANDLE;
    FletchVkAlloc na_v, na_i;
    memset(&na_v, 0, sizeof(na_v));
    memset(&na_i, 0, sizeof(na_i));
    size_t ncap_v = vbytes;
    size_t ncap_i = ibytes;
    if (need_new_v) {
        size_t prev_v = force_alloc ? 0u : ms->dyn_vcap[chosen];
        size_t dbl_v = prev_v > SIZE_MAX / 2u ? SIZE_MAX : prev_v * 2u;
        ncap_v = vbytes > dbl_v ? vbytes : (prev_v == 0u ? vbytes : dbl_v);
        if (!vk_create_buffer_suballoc(win, (VkDeviceSize)ncap_v, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, mflags, &nb_v, &na_v)) return 0;
    }
    if (need_new_i) {
        size_t prev_i = force_alloc ? 0u : ms->dyn_icap[chosen];
        size_t dbl_i = prev_i > SIZE_MAX / 2u ? SIZE_MAX : prev_i * 2u;
        ncap_i = ibytes > dbl_i ? ibytes : (prev_i == 0u ? ibytes : dbl_i);
        if (!vk_create_buffer_suballoc(win, (VkDeviceSize)ncap_i, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, mflags, &nb_i, &na_i)) {
            if (nb_v != VK_NULL_HANDLE) vk_retire_buf_alloc_safe(win, nb_v, na_v);
            return 0;
        }
    }
    FletchVkAlloc dst_va = need_new_v ? na_v : ms->dyn_valloc[chosen];
    FletchVkAlloc dst_ia = need_new_i ? na_i : ms->dyn_ialloc[chosen];
    if (!vk_write_alloc(win, dst_va, verts, vbytes) || !vk_write_alloc(win, dst_ia, indices, ibytes)) {
        if (nb_v != VK_NULL_HANDLE) vk_retire_buf_alloc_safe(win, nb_v, na_v);
        if (nb_i != VK_NULL_HANDLE) vk_retire_buf_alloc_safe(win, nb_i, na_i);
        return 0;
    }
    if (!ms->is_dynamic) {
        vk_retire_buf_alloc_safe(win, ms->vbuf, ms->valloc);
        vk_retire_buf_alloc_safe(win, ms->ibuf, ms->ialloc);
        ms->vbuf = VK_NULL_HANDLE; memset(&ms->valloc, 0, sizeof(ms->valloc)); ms->vbuf_cap = 0u;
        ms->ibuf = VK_NULL_HANDLE; memset(&ms->ialloc, 0, sizeof(ms->ialloc)); ms->ibuf_cap = 0u;
        ms->is_dynamic = 1u;
    }
    if (need_new_v) {
        if (ms->dyn_vbuf[chosen] != VK_NULL_HANDLE) vk_retire_buf_alloc_safe(win, ms->dyn_vbuf[chosen], ms->dyn_valloc[chosen]);
        ms->dyn_vbuf[chosen] = nb_v; ms->dyn_valloc[chosen] = na_v; ms->dyn_vcap[chosen] = ncap_v;
    }
    if (need_new_i) {
        if (ms->dyn_ibuf[chosen] != VK_NULL_HANDLE) vk_retire_buf_alloc_safe(win, ms->dyn_ibuf[chosen], ms->dyn_ialloc[chosen]);
        ms->dyn_ibuf[chosen] = nb_i; ms->dyn_ialloc[chosen] = na_i; ms->dyn_icap[chosen] = ncap_i;
    }
    ms->dyn_drawn_frame[chosen] = 0u;
    ms->active_dyn_slot = chosen;
    ms->vbuf = ms->dyn_vbuf[chosen];
    ms->ibuf = ms->dyn_ibuf[chosen];
    ms->vbuf_cap = ms->dyn_vcap[chosen];
    ms->ibuf_cap = ms->dyn_icap[chosen];
    vk_retire_buf_alloc_safe(win, ms->tbuf, ms->talloc);
    ms->tbuf = VK_NULL_HANDLE; memset(&ms->talloc, 0, sizeof(ms->talloc));
    if (ms->vert_count != (uint32_t)vert_count) {
        vk_retire_buf_alloc_safe(win, ms->sbuf, ms->salloc);
        ms->sbuf = VK_NULL_HANDLE; memset(&ms->salloc, 0, sizeof(ms->salloc));
        ms->sbuf_cap = 0u;
        ms->skin_count = 0u;
    }
    ms->tbuf_cap = 0u;
    ms->tang_count = 0u;
    ms->vert_count = (uint32_t)vert_count;
    ms->index_count = (uint32_t)index_count;
    return 1;
#else
    (void)handle; (void)slot; (void)gen; (void)verts; (void)vert_count; (void)indices; (void)index_count;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(mesh_destroy)(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost || slot >= win->vk_mesh_len) return 0;
    FletchVkMeshSlot *ms = &win->vk_meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    if (ms->is_dynamic) {
        for (uint32_t fi = 0u; fi < FLETCH_VK_FRAMES_IN_FLIGHT; fi++) {
            vk_retire_buf_alloc_safe(win, ms->dyn_vbuf[fi], ms->dyn_valloc[fi]);
            ms->dyn_vbuf[fi] = VK_NULL_HANDLE; memset(&ms->dyn_valloc[fi], 0, sizeof(ms->dyn_valloc[fi])); ms->dyn_vcap[fi] = 0u;
            vk_retire_buf_alloc_safe(win, ms->dyn_ibuf[fi], ms->dyn_ialloc[fi]);
            ms->dyn_ibuf[fi] = VK_NULL_HANDLE; memset(&ms->dyn_ialloc[fi], 0, sizeof(ms->dyn_ialloc[fi])); ms->dyn_icap[fi] = 0u;
        }
        ms->is_dynamic = 0u; ms->active_dyn_slot = 0u; ms->vbuf = VK_NULL_HANDLE; ms->ibuf = VK_NULL_HANDLE;
    } else {
        vk_retire_buf_alloc_safe(win, ms->ibuf, ms->ialloc); ms->ibuf = VK_NULL_HANDLE; memset(&ms->ialloc, 0, sizeof(ms->ialloc));
        vk_retire_buf_alloc_safe(win, ms->vbuf, ms->valloc); ms->vbuf = VK_NULL_HANDLE; memset(&ms->valloc, 0, sizeof(ms->valloc));
    }
    vk_retire_buf_alloc_safe(win, ms->tbuf, ms->talloc); ms->tbuf = VK_NULL_HANDLE; memset(&ms->talloc, 0, sizeof(ms->talloc));
    vk_retire_buf_alloc_safe(win, ms->sbuf, ms->salloc); ms->sbuf = VK_NULL_HANDLE; memset(&ms->salloc, 0, sizeof(ms->salloc));
    ms->vert_count = 0u;
    ms->index_count = 0u;
    ms->tang_count = 0u;
    ms->skin_count = 0u;
    ms->vbuf_cap = 0u;
    ms->ibuf_cap = 0u;
    ms->tbuf_cap = 0u;
    ms->sbuf_cap = 0u;
    ms->alive = 0u;
    ms->gen = (ms->gen == 0xFFFFFFFFu) ? 1u : (ms->gen + 1u);
    if (win->vk_mesh_free_len == win->vk_mesh_free_cap) {
        if (win->vk_mesh_free_cap > SIZE_MAX / 2u) return 1;
        size_t nc = win->vk_mesh_free_cap == 0u ? 16u : win->vk_mesh_free_cap * 2u;
        if (nc > SIZE_MAX / sizeof(uint32_t)) return 1;
        uint32_t *nf = realloc(win->vk_mesh_free, nc * sizeof(uint32_t));
        if (nf == NULL) return 1;
        win->vk_mesh_free = nf;
        win->vk_mesh_free_cap = nc;
    }
    win->vk_mesh_free[win->vk_mesh_free_len++] = slot;
    return 1;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(mesh_valid)(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost || slot >= win->vk_mesh_len) return 0;
    FletchVkMeshSlot *ms = &win->vk_meshes[slot];
    return (ms->alive && ms->gen == gen && ms->vbuf != VK_NULL_HANDLE && ms->ibuf != VK_NULL_HANDLE) ? 1 : 0;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

void FLETCH_VK_FN(set_pending_tangents)(uint64_t handle, const float *tangs, size_t vec4_count) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (tangs == NULL || vec4_count == 0u) {
        win->vk_pending_tang_count = 0u;
        return;
    }
    if (vec4_count > SIZE_MAX / (4u * sizeof(float))) return;
    size_t vcount = vec4_count;
    size_t nfloats = vcount * 4u;
    if (nfloats > win->vk_pending_tang_cap) {
        float *nf = realloc(win->vk_pending_tangs, nfloats * sizeof(float));
        if (nf == NULL) { win->vk_pending_tang_count = 0u; return; }
        win->vk_pending_tangs = nf;
        win->vk_pending_tang_cap = nfloats;
    }
    memcpy(win->vk_pending_tangs, tangs, nfloats * sizeof(float));
    win->vk_pending_tang_count = vcount;
#else
    (void)handle; (void)tangs; (void)vec4_count;
#endif
}

int32_t FLETCH_VK_FN(mesh_set_tangents)(uint64_t handle, uint32_t slot, uint32_t gen, const float *tangs, size_t vec4_count) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost || slot >= win->vk_mesh_len) return 0;
    FletchVkMeshSlot *ms = &win->vk_meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    if (tangs == NULL || vec4_count == 0u) {
        vk_retire_buf_alloc_safe(win, ms->tbuf, ms->talloc);
        ms->tbuf = VK_NULL_HANDLE;
        memset(&ms->talloc, 0, sizeof(ms->talloc));
        ms->tbuf_cap = 0u;
        ms->tang_count = 0u;
        return 1;
    }
    size_t vcount = vec4_count;
    if (vcount > SIZE_MAX / (4u * sizeof(float))) return 0;
    size_t tbytes = vcount * 4u * sizeof(float);
    VkBuffer tb = VK_NULL_HANDLE;
    FletchVkAlloc ta;
    memset(&ta, 0, sizeof(ta));
    VkDeviceSize cap = (VkDeviceSize)tbytes;
    if (!vk_create_buffer_suballoc(win, cap, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &tb, &ta)) return 0;
    if (!vk_write_alloc(win, ta, tangs, tbytes)) {
        vkDestroyBuffer(win->vk_dev, tb, NULL);
        vk_free_alloc(win, ta);
        return 0;
    }
    vk_retire_buf_alloc_safe(win, ms->tbuf, ms->talloc);
    ms->tbuf = tb; ms->talloc = ta; ms->tbuf_cap = (size_t)cap; ms->tang_count = (uint32_t)vcount;
    return 1;
#else
    (void)handle; (void)slot; (void)gen; (void)tangs; (void)vec4_count;
    return 0;
#endif
}

void FLETCH_VK_FN(set_pending_skin_palette)(uint64_t handle, const float *bones, size_t float_count) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (bones == NULL || float_count < 16u) {
        win->vk_pending_skin_count = 0u;
        return;
    }
    size_t active = float_count / 16u;
    if (active > 64u) active = 64u;
    for (size_t i = 0u; i < 64u; i++) {
        float *dst = &win->vk_pending_skin_bones[i * 16u];
        int finite = (i < active);
        if (finite) {
            const float *src = &bones[i * 16u];
            for (int k = 0; k < 16; k++) {
                if (!isfinite(src[k])) { finite = 0; break; }
            }
            if (finite) {
                memcpy(dst, src, 16u * sizeof(float));
                continue;
            }
        }
        memset(dst, 0, 16u * sizeof(float));
        dst[0] = 1.0f; dst[5] = 1.0f; dst[10] = 1.0f; dst[15] = 1.0f;
    }
    win->vk_pending_skin_count = (uint32_t)active;
#else
    (void)handle; (void)bones; (void)float_count;
#endif
}

int32_t FLETCH_VK_FN(mesh_set_skin)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const uint8_t *joints,
    size_t joint_count,
    const float *weights,
    size_t weight_count
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost || slot >= win->vk_mesh_len) return 0;
    FletchVkMeshSlot *ms = &win->vk_meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    if (joints == NULL || joint_count == 0u || weights == NULL || weight_count == 0u) {
        vk_retire_buf_alloc_safe(win, ms->sbuf, ms->salloc);
        ms->sbuf = VK_NULL_HANDLE;
        memset(&ms->salloc, 0, sizeof(ms->salloc));
        ms->sbuf_cap = 0u;
        ms->skin_count = 0u;
        return 1;
    }
    size_t vcount = (size_t)ms->vert_count;
    if (vcount == 0u || vcount > SIZE_MAX / 4u || vcount > SIZE_MAX / sizeof(FletchVkSkinVert)) return 0;
    size_t need = vcount * 4u;
    if (joint_count != need || weight_count != need) return 0;
    size_t sbytes = vcount * sizeof(FletchVkSkinVert);
    VkBuffer sb = VK_NULL_HANDLE;
    FletchVkAlloc sa;
    memset(&sa, 0, sizeof(sa));
    FletchVkSkinVert *ptr = NULL;
    int did_map = 0;
    VkDeviceSize cap = (VkDeviceSize)sbytes;
    if (!vk_create_buffer_suballoc(win, cap, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &sb, &sa)) return 0;
    if (sa.mapped != NULL) {
        ptr = (FletchVkSkinVert *)((uint8_t *)sa.mapped + sa.off);
    } else {
        if (vkMapMemory(win->vk_dev, sa.mem, sa.off, cap, 0u, (void **)&ptr) != VK_SUCCESS || ptr == NULL) {
            vkDestroyBuffer(win->vk_dev, sb, NULL);
            vk_free_alloc(win, sa);
            return 0;
        }
        did_map = 1;
    }
    for (size_t i = 0u; i < vcount; i++) {
        size_t b = i * 4u;
        uint8_t j0 = joints[b] < 64u ? joints[b] : 0u;
        uint8_t j1 = joints[b + 1u] < 64u ? joints[b + 1u] : 0u;
        uint8_t j2 = joints[b + 2u] < 64u ? joints[b + 2u] : 0u;
        uint8_t j3 = joints[b + 3u] < 64u ? joints[b + 3u] : 0u;
        float w0 = (joints[b] < 64u && isfinite(weights[b]) && weights[b] > 0.0f) ? weights[b] : 0.0f;
        float w1 = (joints[b + 1u] < 64u && isfinite(weights[b + 1u]) && weights[b + 1u] > 0.0f) ? weights[b + 1u] : 0.0f;
        float w2 = (joints[b + 2u] < 64u && isfinite(weights[b + 2u]) && weights[b + 2u] > 0.0f) ? weights[b + 2u] : 0.0f;
        float w3 = (joints[b + 3u] < 64u && isfinite(weights[b + 3u]) && weights[b + 3u] > 0.0f) ? weights[b + 3u] : 0.0f;
        float wsum = w0 + w1 + w2 + w3;
        if (isfinite(wsum) && wsum > 1e-6f) {
            float inv_w = 1.0f / wsum;
            ptr[i] = (FletchVkSkinVert){ j0, j1, j2, j3, w0 * inv_w, w1 * inv_w, w2 * inv_w, w3 * inv_w };
        } else {
            ptr[i] = (FletchVkSkinVert){ 0u, 0u, 0u, 0u, 0.0f, 0.0f, 0.0f, 0.0f };
        }
    }
    if (did_map) vkUnmapMemory(win->vk_dev, sa.mem);
    vk_retire_buf_alloc_safe(win, ms->sbuf, ms->salloc);
    ms->sbuf = sb; ms->salloc = sa; ms->sbuf_cap = (size_t)cap; ms->skin_count = (uint32_t)vcount;
    return 1;
#else
    (void)handle; (void)slot; (void)gen; (void)joints; (void)joint_count; (void)weights; (void)weight_count;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(submit_mesh_3d)(
    uint64_t handle,
    uint32_t mesh_slot,
    uint32_t mesh_gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const FLETCH_VK_TYPE(Instance3D) *instances,
    size_t instance_count,
    const FLETCH_VK_TYPE(Uniforms3D) *uniforms
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || uniforms == NULL) {
        if (handle != 0u) ((FLETCH_VK_WIN *)(uintptr_t)handle)->vk_pending_skin_count = 0u;
        return 0;
    }
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost) { win->vk_pending_skin_count = 0u; return 0; }
    if (instance_count == 0u) { win->vk_pending_skin_count = 0u; return 1; }
    if (instances == NULL) { win->vk_pending_skin_count = 0u; return 0; }
    if (mesh_gen == 0u || mesh_slot >= win->vk_mesh_len) { win->vk_pending_skin_count = 0u; return 1; }
    FletchVkMeshSlot *ms = &win->vk_meshes[mesh_slot];
    if (!ms->alive || ms->gen != mesh_gen || ms->vbuf == VK_NULL_HANDLE || ms->ibuf == VK_NULL_HANDLE) { win->vk_pending_skin_count = 0u; return 1; }
    FLETCH_VK_TYPE(DrawCmd) cmd = { 0u, ms->index_count, tex_slot, tex_gen };
    if (ms->is_dynamic) {
        ms->dyn_drawn_frame[ms->active_dyn_slot] = win->vk_submit_seq + 1u;
    }
    return vk_submit_common(win, 1, NULL, (size_t)ms->vert_count * sizeof(FLETCH_VK_TYPE(Vertex3D)), NULL, ms->index_count, &cmd, 1u, instances, instance_count, uniforms, ms->vbuf, ms->ibuf, ms->tbuf, ms->tang_count, ms->sbuf, ms->skin_count);
#else
    (void)handle; (void)mesh_slot; (void)mesh_gen; (void)tex_slot; (void)tex_gen; (void)instances; (void)instance_count; (void)uniforms;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(has_swapchain)(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return 0;
    return (((FLETCH_VK_WIN *)(uintptr_t)handle)->vk_swapchain != VK_NULL_HANDLE) ? 1 : 0;
#else
    (void)handle;
    return 0;
#endif
}

#if FLETCH_HAVE_VK_RENDER
// Scans GLSL source for `token` outside line/block comments and string literals.
static int vk_glsl_has_token(const char *src, const char *token) {
    if (src == NULL || token == NULL) return 0;
    size_t len = strlen(src);
    size_t tlen = strlen(token);
    if (tlen == 0u || len < tlen) return 0;
    size_t i = 0u;
    while (i + tlen <= len) {
        if (src[i] == '/' && i + 1u < len) {
            if (src[i + 1u] == '/') {
                i += 2u;
                while (i < len && src[i] != '\n') i++;
                continue;
            }
            if (src[i + 1u] == '*') {
                i += 2u;
                while (i + 1u < len && !(src[i] == '*' && src[i + 1u] == '/')) i++;
                i = (i + 1u < len) ? i + 2u : len;
                continue;
            }
        }
        if (src[i] == '"') {
            i++;
            while (i < len) {
                char q = src[i++];
                if (q == '\\' && i < len) { i++; continue; }
                if (q == '"') break;
            }
            continue;
        }
        if (src[i] == token[0] && memcmp(src + i, token, tlen) == 0) return 1;
        i++;
    }
    return 0;
}
#endif

uint64_t FLETCH_VK_FN(shader_create)(uint64_t handle, const uint8_t *glsl_src, size_t glsl_len) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || glsl_src == NULL || glsl_len == 0u || glsl_len >= 16u * 1024u * 1024u) return 0u;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_sh_vs == VK_NULL_HANDLE) return 0u;
    char *zsrc = malloc(glsl_len + 1u);
    if (zsrc == NULL) return 0u;
    memcpy(zsrc, glsl_src, glsl_len);
    zsrc[glsl_len] = '\0';
    if (win->vk_shaderc == NULL) {
        win->vk_shaderc = shaderc_compiler_initialize();
    }
    if (win->vk_shaderc == NULL) { free(zsrc); return 0u; }
    int is_quad = vk_glsl_has_token(zsrc, "in vec2 _q_uv;");
    int uses_screen = vk_glsl_has_token(zsrc, "binding=5");
    VkShaderModule fs = vk_compile_glsl(win, win->vk_shaderc, zsrc, shaderc_glsl_fragment_shader);
    free(zsrc);
    if (fs == VK_NULL_HANDLE) return 0u;

    uint32_t slot = 0u;
    if (win->vk_sh_free_len > 0u) {
        slot = win->vk_sh_free[--win->vk_sh_free_len];
    } else {
        if (win->vk_sh_len == win->vk_sh_cap) {
            size_t nc = win->vk_sh_cap == 0u ? 8u : win->vk_sh_cap * 2u;
            FletchVkShaderSlot *ns = realloc(win->vk_shaders, nc * sizeof(FletchVkShaderSlot));
            if (ns == NULL) { vkDestroyShaderModule(win->vk_dev, fs, NULL); return 0u; }
            memset(ns + win->vk_sh_cap, 0, (nc - win->vk_sh_cap) * sizeof(FletchVkShaderSlot));
            win->vk_shaders = ns; win->vk_sh_cap = nc;
        }
        slot = (uint32_t)win->vk_sh_len++;
        win->vk_shaders[slot].gen = 1u;
    }
    FletchVkShaderSlot *ss = &win->vk_shaders[slot];
    ss->is_quad = (uint8_t)is_quad;
    ss->uses_screen = (uint8_t)uses_screen;
    for (uint32_t b = 0u; b < 4u; b++) {
        ss->pipes[b] = VK_NULL_HANDLE;
        ss->pipes_msaa[b] = VK_NULL_HANDLE;
        ss->pipes_hdr[b] = VK_NULL_HANDLE;
        ss->pipes_msaa_hdr[b] = VK_NULL_HANDLE;
    }
    ss->fs_mod = fs;
    ss->alive = 1u;
    return (uint64_t)slot | ((uint64_t)ss->gen << 32u);
#else
    (void)handle; (void)glsl_src; (void)glsl_len;
    return 0u;
#endif
}

int32_t FLETCH_VK_FN(shader_destroy)(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_sh_len) return 0;
    FletchVkShaderSlot *ss = &win->vk_shaders[slot];
    if (!ss->alive || ss->gen != gen) return 0;
    for (uint32_t b = 0u; b < 4u; b++) {
        vk_retire_pipe_safe(win, ss->pipes[b]); ss->pipes[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, ss->pipes_msaa[b]); ss->pipes_msaa[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, ss->pipes_hdr[b]); ss->pipes_hdr[b] = VK_NULL_HANDLE;
        vk_retire_pipe_safe(win, ss->pipes_msaa_hdr[b]); ss->pipes_msaa_hdr[b] = VK_NULL_HANDLE;
    }
    for (size_t pi = 0u; pi < win->vk_st_pipes_cap; pi++) {
        if (win->vk_st_pipes[pi].state == 1u &&
            win->vk_st_pipes[pi].key.kind != 0u &&
            win->vk_st_pipes[pi].key.sh_slot == slot &&
            win->vk_st_pipes[pi].key.sh_gen == gen) {
            vk_retire_pipe_safe(win, win->vk_st_pipes[pi].pipe);
            win->vk_st_pipes[pi].state = 2u;
            win->vk_st_pipes[pi].pipe = VK_NULL_HANDLE;
            if (win->vk_st_pipes_len > 0u) win->vk_st_pipes_len--;
            win->vk_st_pipes_tomb++;
        }
    }
    vk_retire_sh_mod_safe(win, ss->fs_mod);
    ss->fs_mod = VK_NULL_HANDLE;
    ss->alive = 0u;
    ss->uses_screen = 0u;
    ss->gen = (ss->gen == 0xFFFFFFFFu) ? 1u : ss->gen + 1u;
    if (win->vk_sh_free_len == win->vk_sh_free_cap) {
        size_t nc = win->vk_sh_free_cap == 0u ? 8u : win->vk_sh_free_cap * 2u;
        uint32_t *nf = realloc(win->vk_sh_free, nc * sizeof(uint32_t));
        if (nf != NULL) { win->vk_sh_free = nf; win->vk_sh_free_cap = nc; }
    }
    if (win->vk_sh_free_len < win->vk_sh_free_cap) win->vk_sh_free[win->vk_sh_free_len++] = slot;
    return win->vk_lost ? 0 : 1;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

// Batched instanced custom 2D shader quad draw (`64 B` per quad: rect, atlas UV, tint, aux).
static int32_t vk_shader_draw_quads_ex(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    uint32_t depth_slot,
    uint32_t depth_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    const float *quads_f32,
    size_t quads_f32_len,
    int force_bilinear
) {
#if FLETCH_HAVE_VK_RENDER
    // Validate target state, quad slice, and shader slot; flush pending 2D batches first.
    if (handle == 0u || gen == 0u || frame_bytes == NULL || frame_len < 32u) return 0;
    size_t quad_count = quads_f32_len / 16u;
    if (quad_count == 0u || quads_f32 == NULL) return 1;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_sh_len) return 0;
    FletchVkShaderSlot *ss = &win->vk_shaders[slot];
    if (!ss->alive || ss->gen != gen || !ss->is_quad) return 0;
    if (!vk_flush_2d_internal(win)) return 0;

    // Resolve active swapchain or RT framebuffer and clip scissor rectangle in physical pixels.
    VkImage img = VK_NULL_HANDLE;
    VkImageLayout *layout = NULL;
    VkFramebuffer fb = VK_NULL_HANDLE;
    uint32_t aw = 0u, ah = 0u;
    int32_t *pend_clear = NULL;
    uint8_t *clr = NULL;
    vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
    if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) return 0;

    double scx = (win->vk_rt_depth == 0 && win->width > 0u) ? ((double)aw / (double)win->width) : 1.0;
    double scy = (win->vk_rt_depth == 0 && win->height > 0u) ? ((double)ah / (double)win->height) : 1.0;
    int64_t x0 = 0, y0 = 0, x1 = (int64_t)aw, y1 = (int64_t)ah;
    if (win->scissor_enabled) {
        int64_t sx0 = (int64_t)floor((double)win->scissor_x * scx);
        int64_t sy0 = (int64_t)floor((double)win->scissor_y * scy);
        int64_t sx1 = (int64_t)ceil(((double)win->scissor_x + (double)win->scissor_w) * scx);
        int64_t sy1 = (int64_t)ceil(((double)win->scissor_y + (double)win->scissor_h) * scy);
        if (sx0 > x0) x0 = sx0;
        if (sy0 > y0) y0 = sy0;
        if (sx1 < x1) x1 = sx1;
        if (sy1 < y1) y1 = sy1;
    }
    if (x1 <= x0 || y1 <= y0) return 1;
    VkRect2D sc = { .offset = { .x = (int32_t)x0, .y = (int32_t)y0 }, .extent = { .width = (uint32_t)(x1 - x0), .height = (uint32_t)(y1 - y0) } };

    // Bind source color texture (or white fallback when sampling active RT) and shadow view.
    VkImageView src_view = win->vk_white.view;
    VkSampler src_samp = win->vk_samplers[0];
    FletchVkTexSlot *ts_slot = NULL;
    if (tex_gen != 0u && tex_slot < win->vk_tex_len) {
        FletchVkTexSlot *cand = &win->vk_tex[tex_slot];
        if (cand->alive && cand->gen == tex_gen && !cand->is_depth && cand->view != VK_NULL_HANDLE && cand->image != img && !vk_is_active_rt_tex(win, tex_slot, tex_gen)) {
            src_view = cand->view;
            src_samp = force_bilinear ? win->vk_samplers[10] : vk_tex_sampler(win, cand);
            ts_slot = cand;
        }
    }
    VkImageView d_view = win->vk_dummy_shadow_view;
    FletchVkTexSlot *ds_slot = NULL;
    if (depth_gen != 0u && depth_slot < win->vk_tex_len) {
        FletchVkTexSlot *cand = &win->vk_tex[depth_slot];
        if (cand->alive && cand->gen == depth_gen && cand->is_depth && cand->view != VK_NULL_HANDLE && !vk_is_active_rt_tex(win, depth_slot, depth_gen)) {
            d_view = cand->view;
            ds_slot = cand;
        }
    }
    VkImageView sh_bv = (win->vk_bound_shadow_view != VK_NULL_HANDLE) ? win->vk_bound_shadow_view : win->vk_dummy_shadow_view;

    // Upload frame uniforms, shader params, and packed quad buffer into per-frame ring slices.
    if (quad_count > (SIZE_MAX - 65536u) / 64u) return 0;
    size_t quad_bytes = quad_count * 64u;
    if (!vk_arena_ensure_cap(win, 32u + 4096u + (VkDeviceSize)quad_bytes + 3u * vk_max_align(16u, win->vk_ubo_align))) return 0;
    VkBuffer frame_buf = VK_NULL_HANDLE, params_buf = VK_NULL_HANDLE, quad_buf = VK_NULL_HANDLE;
    VkDeviceSize frame_off = 0u, params_off = 0u, quad_off = 0u;
    void *frame_ptr = NULL, *params_ptr = NULL, *quad_ptr = NULL;
    if (!vk_arena_alloc(win, 32u, win->vk_ubo_align, &frame_buf, &frame_off, &frame_ptr) ||
        !vk_arena_alloc(win, 4096u, win->vk_ubo_align, &params_buf, &params_off, &params_ptr) ||
        !vk_arena_alloc(win, (VkDeviceSize)quad_bytes, 16u, &quad_buf, &quad_off, &quad_ptr)) return 0;
    uint8_t frame_copy[32];
    memcpy(frame_copy, frame_bytes, 32u);
    if (!FLETCH_VK_IS_ANDROID && win->vk_rt_depth == 0) {
        float res_wh[2] = { (float)aw, (float)ah };
        float dpr_v = (float)FLETCH_VK_WL_SCALE(win);
        memcpy(frame_copy, res_wh, sizeof(res_wh));
        memcpy(frame_copy + 12u, &dpr_v, sizeof(dpr_v));
    }
    memcpy(frame_ptr, frame_copy, 32u);
    size_t copy_n = (params_bytes != NULL && params_len > 0u) ? (params_len < 4096u ? params_len : 4096u) : 0u;
    memset(params_ptr, 0, 4096u);
    if (copy_n > 0u) memcpy(params_ptr, params_bytes, copy_n);
    if (scx != 1.0 || scy != 1.0) {
        float *qd = (float *)quad_ptr;
        float fx = (float)scx;
        float fy = (float)scy;
        for (size_t qi = 0u; qi < quad_count; qi++) {
            size_t b = qi * 16u;
            memcpy(qd + b, quads_f32 + b, 64u);
            qd[b + 0u] *= fx;
            qd[b + 1u] *= fy;
            qd[b + 2u] *= fx;
            qd[b + 3u] *= fy;
        }
    } else {
        memcpy(quad_ptr, quads_f32, quad_bytes);
    }

    // Resolve pipeline and descriptor set before recording any command buffer mutations or transitions.
    int is_hdr = vk_active_is_hdr(win);
    int do_clear = (*pend_clear || *layout == VK_IMAGE_LAYOUT_UNDEFINED);
    int is_msaa = (vk_active_msaa(win) > 1u);
    uint32_t bm = win->blend_mode < 7u ? win->blend_mode : 0u;
    uint32_t sm = win->stencil_mode <= 4u ? win->stencil_mode : 0u;
    VkPipeline sh_pipe = vk_get_2d_st_pipe(win, 2u, slot, gen, is_hdr, is_msaa, bm, sm);
    if (sh_pipe == VK_NULL_HANDLE) return 0;
    VkDescriptorSet sh_ds = VK_NULL_HANDLE;
    if (!vk_alloc_frame_desc(win, win->vk_sh_dsl, &sh_ds)) return 0;
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) return 0;

    // Optionally capture the active color target before drawing shaders that call `sample_screen`.
    VkImageView sc_view = win->vk_white.view;
    VkSampler sc_samp = win->vk_samplers[0];
    if (ss->uses_screen) {
        VkFormat grab_fmt = is_hdr ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM;
        VkImageView gv = vk_capture_screen_grab(win, cb, img, layout, aw, ah, grab_fmt, is_msaa, do_clear, clr);
        if (gv != VK_NULL_HANDLE) {
            sc_view = gv;
            sc_samp = win->vk_samplers[10];
        }
    }

    // Populate the 10-binding descriptor set (frame, params, color, depth, shadow, screen, aux 0..3).
    VkDescriptorBufferInfo fbi = { .buffer = frame_buf, .offset = frame_off, .range = 32u };
    VkDescriptorBufferInfo pbi = { .buffer = params_buf, .offset = params_off, .range = 4096u };
    VkDescriptorImageInfo sii = { .sampler = src_samp, .imageView = src_view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo dii = { .sampler = win->vk_shadow_sampler, .imageView = d_view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo sh_ii = { .sampler = win->vk_shadow_sampler, .imageView = sh_bv, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo sc_ii = { .sampler = sc_samp, .imageView = sc_view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo aux_ii[4];
    FletchVkTexSlot *aux_slots[4] = { NULL, NULL, NULL, NULL };
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        VkImageView av = win->vk_white.view;
        VkSampler asp = win->vk_samplers[0];
        uint32_t aslot = win->vk_c2d_aux_slot[ai];
        uint32_t agen = win->vk_c2d_aux_gen[ai];
        if (agen != 0u && aslot < win->vk_tex_len) {
            FletchVkTexSlot *cand = &win->vk_tex[aslot];
            if (cand->alive && cand->gen == agen && !cand->is_depth && cand->view != VK_NULL_HANDLE && cand->image != img && !vk_is_active_rt_tex(win, aslot, agen)) {
                av = cand->view;
                asp = vk_tex_sampler(win, cand);
                aux_slots[ai] = cand;
            }
        }
        aux_ii[ai].sampler = asp;
        aux_ii[ai].imageView = av;
        aux_ii[ai].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    VkWriteDescriptorSet ws[10] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &fbi },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &pbi },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &dii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sh_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 5u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sc_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 6u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &aux_ii[0] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 7u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &aux_ii[1] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 8u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &aux_ii[2] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 9u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &aux_ii[3] },
    };
    vkUpdateDescriptorSets(win->vk_dev, 10u, ws, 0u, NULL);

    if (ds_slot != NULL) vk_ensure_rt_depth_resolved(win, depth_slot, depth_gen);
    int need_trans = (ts_slot != NULL && ts_slot->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) ||
                     (ds_slot != NULL && ds_slot->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        if (aux_slots[ai] != NULL && aux_slots[ai]->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) need_trans = 1;
    }
    if (need_trans) vk_end_active_rp(win);
    if (ts_slot != NULL && ts_slot->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        vk_transition_image(cb, ts_slot->image, ts_slot->layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        ts_slot->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        if (aux_slots[ai] != NULL && aux_slots[ai]->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
            vk_transition_image(cb, aux_slots[ai]->image, aux_slots[ai]->layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            aux_slots[ai]->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
    }
    if (ds_slot != NULL && ds_slot->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        vk_transition_image_ex(cb, ds_slot->image, vk_depth_barrier_aspect(win), 0u, 1u,
            ds_slot->layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        ds_slot->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        vk_sync_rt_depth_tex_layout(win, depth_slot, depth_gen, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    if (!vk_begin_color_rp(win, cb, img, layout, fb, aw, ah, pend_clear, clr, is_msaa, is_hdr)) return 0;
    vk_cmd_bind_pipe(win, cb, sh_pipe, win->vk_sh_layout);
    vk_cmd_set_stref(win, cb, win->stencil_ref);
    VkViewport vp = { .x = 0.0f, .y = 0.0f, .width = (float)aw, .height = (float)ah, .minDepth = 0.0f, .maxDepth = 1.0f };
    vk_cmd_set_vp(win, cb, vp);
    vk_cmd_set_sc(win, cb, sc);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, win->vk_sh_layout, 0u, 1u, &sh_ds, 0u, NULL);
    win->vk_rp_ds_valid[0] = 0u;
    vk_cmd_bind_vb(win, cb, 0u, quad_buf, quad_off);
    vkCmdDraw(cb, 6u, (uint32_t)quad_count, 0u, 0u);
    return 1;
#else
    (void)handle; (void)slot; (void)gen; (void)tex_slot; (void)tex_gen; (void)depth_slot; (void)depth_gen;
    (void)frame_bytes; (void)frame_len; (void)params_bytes; (void)params_len;
    (void)quads_f32; (void)quads_f32_len; (void)force_bilinear;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(shader_draw_quads)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    const float *quads,
    size_t quad_count
) {
    if (quad_count > SIZE_MAX / 16u) return 0;
    return vk_shader_draw_quads_ex(handle, slot, gen, tex_slot, tex_gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len, quads, quad_count * 16u, 0);
}

int32_t FLETCH_VK_FN(shader_draw_tex_depth)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    uint32_t depth_slot,
    uint32_t depth_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    int32_t has_dst,
    float dst_x,
    float dst_y,
    float dst_w,
    float dst_h
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u || frame_bytes == NULL || frame_len < 32u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_sh_len) return 0;
    FletchVkShaderSlot *ss = &win->vk_shaders[slot];
    if (!ss->alive || ss->gen != gen) return 0;
    int use_dst = (has_dst & 1) != 0;
    int force_bilinear = (has_dst & 2) != 0;
    if (ss->is_quad) {
        float fw = 0.0f, fh = 0.0f;
        memcpy(&fw, frame_bytes, sizeof(float));
        memcpy(&fh, frame_bytes + 4u, sizeof(float));
        float qx = use_dst ? dst_x : 0.0f;
        float qy = use_dst ? dst_y : 0.0f;
        float qw = use_dst ? dst_w : fw;
        float qh = use_dst ? dst_h : fh;
        if (!isfinite(qx) || !isfinite(qy) || !isfinite(qw) || !isfinite(qh) || qw <= 0.0f || qh <= 0.0f) return 1;
        float single_quad[16] = {
            qx, qy, qw, qh,
            0.0f, 0.0f, 1.0f, 1.0f,
            1.0f, 1.0f, 1.0f, 1.0f,
            0.0f, 0.0f, 0.0f, 0.0f,
        };
        return vk_shader_draw_quads_ex(handle, slot, gen, tex_slot, tex_gen, depth_slot, depth_gen, frame_bytes, frame_len, params_bytes, params_len, single_quad, 16u, force_bilinear);
    }
    if (!vk_flush_2d_internal(win)) return 0;

    VkImage img = VK_NULL_HANDLE;
    VkImageLayout *layout = NULL;
    VkFramebuffer fb = VK_NULL_HANDLE;
    uint32_t aw = 0u, ah = 0u;
    int32_t *pend_clear = NULL;
    uint8_t *clr = NULL;
    vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
    if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) return 0;

    double scx = (win->vk_rt_depth == 0 && win->width > 0u) ? ((double)aw / (double)win->width) : 1.0;
    double scy = (win->vk_rt_depth == 0 && win->height > 0u) ? ((double)ah / (double)win->height) : 1.0;
    int64_t x0 = 0, y0 = 0, x1 = (int64_t)aw, y1 = (int64_t)ah;
    if (win->scissor_enabled) {
        int64_t sx0 = (int64_t)floor((double)win->scissor_x * scx);
        int64_t sy0 = (int64_t)floor((double)win->scissor_y * scy);
        int64_t sx1 = (int64_t)ceil(((double)win->scissor_x + (double)win->scissor_w) * scx);
        int64_t sy1 = (int64_t)ceil(((double)win->scissor_y + (double)win->scissor_h) * scy);
        if (sx0 > x0) x0 = sx0;
        if (sy0 > y0) y0 = sy0;
        if (sx1 < x1) x1 = sx1;
        if (sy1 < y1) y1 = sy1;
    }
    if (use_dst) {
        if (!isfinite(dst_x) || !isfinite(dst_y) || !isfinite(dst_w) || !isfinite(dst_h) || dst_w <= 0.0f || dst_h <= 0.0f) return 1;
        double clx = fmax(-1000000.0, fmin(1000000.0, (double)dst_x)) * scx;
        double cly = fmax(-1000000.0, fmin(1000000.0, (double)dst_y)) * scy;
        double clw = fmin(1000000.0, (double)dst_w) * scx;
        double clh = fmin(1000000.0, (double)dst_h) * scy;
        int64_t dx0 = (int64_t)clx;
        int64_t dy0 = (int64_t)cly;
        int64_t dx1 = (int64_t)(clx + clw + 0.5);
        int64_t dy1 = (int64_t)(cly + clh + 0.5);
        if (dx0 > x0) x0 = dx0;
        if (dy0 > y0) y0 = dy0;
        if (dx1 < x1) x1 = dx1;
        if (dy1 < y1) y1 = dy1;
    }
    if (x1 <= x0 || y1 <= y0) return 1;
    VkRect2D sc = { .offset = { .x = (int32_t)x0, .y = (int32_t)y0 }, .extent = { .width = (uint32_t)(x1 - x0), .height = (uint32_t)(y1 - y0) } };

    VkImageView src_view = win->vk_white.view;
    VkSampler src_samp = win->vk_samplers[0];
    FletchVkTexSlot *ts_slot = NULL;
    if (tex_gen != 0u && tex_slot < win->vk_tex_len) {
        FletchVkTexSlot *cand = &win->vk_tex[tex_slot];
        if (cand->alive && cand->gen == tex_gen && !cand->is_depth && cand->view != VK_NULL_HANDLE && cand->image != img && !vk_is_active_rt_tex(win, tex_slot, tex_gen)) {
            src_view = cand->view;
            src_samp = force_bilinear ? win->vk_samplers[10] : vk_tex_sampler(win, cand);
            ts_slot = cand;
        }
    }
    VkImageView d_view = win->vk_dummy_shadow_view;
    FletchVkTexSlot *ds_slot = NULL;
    if (depth_gen != 0u && depth_slot < win->vk_tex_len) {
        FletchVkTexSlot *cand = &win->vk_tex[depth_slot];
        if (cand->alive && cand->gen == depth_gen && cand->is_depth && cand->view != VK_NULL_HANDLE && !vk_is_active_rt_tex(win, depth_slot, depth_gen)) {
            d_view = cand->view; ds_slot = cand;
        }
    }
    VkImageView sh_bv = (win->vk_bound_shadow_view != VK_NULL_HANDLE) ? win->vk_bound_shadow_view : win->vk_dummy_shadow_view;

    if (!vk_arena_ensure_cap(win, 32u + 4096u + 2u * vk_max_align(16u, win->vk_ubo_align))) return 0;
    VkBuffer frame_buf = VK_NULL_HANDLE, params_buf = VK_NULL_HANDLE;
    VkDeviceSize frame_off = 0u, params_off = 0u;
    void *frame_ptr = NULL, *params_ptr = NULL;
    if (!vk_arena_alloc(win, 32u, win->vk_ubo_align, &frame_buf, &frame_off, &frame_ptr) ||
        !vk_arena_alloc(win, 4096u, win->vk_ubo_align, &params_buf, &params_off, &params_ptr)) return 0;
    uint8_t frame_copy[32];
    memcpy(frame_copy, frame_bytes, 32u);
    if (!FLETCH_VK_IS_ANDROID && win->vk_rt_depth == 0) {
        float res_wh[2] = { (float)aw, (float)ah };
        float dpr_v = (float)FLETCH_VK_WL_SCALE(win);
        memcpy(frame_copy, res_wh, sizeof(res_wh));
        memcpy(frame_copy + 12u, &dpr_v, sizeof(dpr_v));
    }
    memcpy(frame_ptr, frame_copy, 32u);
    size_t copy_n = (params_bytes != NULL && params_len > 0u) ? (params_len < 4096u ? params_len : 4096u) : 0u;
    memset(params_ptr, 0, 4096u);
    if (copy_n > 0u) memcpy(params_ptr, params_bytes, copy_n);

    // Resolve pipeline and descriptor set before recording any command buffer mutations or transitions.
    int is_hdr = vk_active_is_hdr(win);
    int do_clear = (*pend_clear || *layout == VK_IMAGE_LAYOUT_UNDEFINED);
    int is_msaa = (vk_active_msaa(win) > 1u);
    uint32_t bm = win->blend_mode < 7u ? win->blend_mode : 0u;
    uint32_t sm = win->stencil_mode <= 4u ? win->stencil_mode : 0u;
    VkPipeline sh_pipe = vk_get_2d_st_pipe(win, 1u, slot, gen, is_hdr, is_msaa, bm, sm);
    if (sh_pipe == VK_NULL_HANDLE) return 0;
    VkDescriptorSet sh_ds = VK_NULL_HANDLE;
    if (!vk_alloc_frame_desc(win, win->vk_sh_dsl, &sh_ds)) return 0;
    VkCommandBuffer cb = vk_ensure_frame_cb(win);
    if (cb == VK_NULL_HANDLE) return 0;

    VkImageView sc_view = win->vk_white.view;
    VkSampler sc_samp = win->vk_samplers[0];
    if (ss->uses_screen) {
        VkFormat grab_fmt = is_hdr ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM;
        VkImageView gv = vk_capture_screen_grab(win, cb, img, layout, aw, ah, grab_fmt, is_msaa, do_clear, clr);
        if (gv != VK_NULL_HANDLE) {
            sc_view = gv;
            sc_samp = win->vk_samplers[10];
        }
    }

    // Populate the 10-binding descriptor set (frame, params, color, depth, shadow, screen, aux 0..3).
    VkDescriptorBufferInfo fbi = { .buffer = frame_buf, .offset = frame_off, .range = 32u };
    VkDescriptorBufferInfo pbi = { .buffer = params_buf, .offset = params_off, .range = 4096u };
    VkDescriptorImageInfo sii = { .sampler = src_samp, .imageView = src_view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo dii = { .sampler = win->vk_shadow_sampler, .imageView = d_view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo sh_ii = { .sampler = win->vk_shadow_sampler, .imageView = sh_bv, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo sc_ii = { .sampler = sc_samp, .imageView = sc_view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo aux_ii[4];
    FletchVkTexSlot *aux_slots[4] = { NULL, NULL, NULL, NULL };
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        VkImageView av = win->vk_white.view;
        VkSampler asp = win->vk_samplers[0];
        uint32_t aslot = win->vk_c2d_aux_slot[ai];
        uint32_t agen = win->vk_c2d_aux_gen[ai];
        if (agen != 0u && aslot < win->vk_tex_len) {
            FletchVkTexSlot *cand = &win->vk_tex[aslot];
            if (cand->alive && cand->gen == agen && !cand->is_depth && cand->view != VK_NULL_HANDLE && cand->image != img && !vk_is_active_rt_tex(win, aslot, agen)) {
                av = cand->view;
                asp = vk_tex_sampler(win, cand);
                aux_slots[ai] = cand;
            }
        }
        aux_ii[ai].sampler = asp;
        aux_ii[ai].imageView = av;
        aux_ii[ai].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    VkWriteDescriptorSet ws[10] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &fbi },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &pbi },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &dii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sh_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 5u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sc_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 6u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &aux_ii[0] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 7u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &aux_ii[1] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 8u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &aux_ii[2] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sh_ds, .dstBinding = 9u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &aux_ii[3] },
    };
    vkUpdateDescriptorSets(win->vk_dev, 10u, ws, 0u, NULL);

    if (ds_slot != NULL) vk_ensure_rt_depth_resolved(win, depth_slot, depth_gen);
    int need_trans = (ts_slot != NULL && ts_slot->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) ||
                     (ds_slot != NULL && ds_slot->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        if (aux_slots[ai] != NULL && aux_slots[ai]->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) need_trans = 1;
    }
    if (need_trans) vk_end_active_rp(win);
    if (ts_slot != NULL && ts_slot->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        vk_transition_image(cb, ts_slot->image, ts_slot->layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        ts_slot->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        if (aux_slots[ai] != NULL && aux_slots[ai]->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
            vk_transition_image(cb, aux_slots[ai]->image, aux_slots[ai]->layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            aux_slots[ai]->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
    }
    if (ds_slot != NULL && ds_slot->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        vk_transition_image_ex(cb, ds_slot->image, vk_depth_barrier_aspect(win), 0u, 1u,
            ds_slot->layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        ds_slot->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        vk_sync_rt_depth_tex_layout(win, depth_slot, depth_gen, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    if (!vk_begin_color_rp(win, cb, img, layout, fb, aw, ah, pend_clear, clr, is_msaa, is_hdr)) return 0;
    vk_cmd_bind_pipe(win, cb, sh_pipe, win->vk_sh_layout);
    vk_cmd_set_stref(win, cb, win->stencil_ref);
    VkViewport vp = { .x = 0.0f, .y = 0.0f, .width = (float)aw, .height = (float)ah, .minDepth = 0.0f, .maxDepth = 1.0f };
    vk_cmd_set_vp(win, cb, vp);
    vk_cmd_set_sc(win, cb, sc);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, win->vk_sh_layout, 0u, 1u, &sh_ds, 0u, NULL);
    win->vk_rp_ds_valid[0] = 0u;
    vkCmdDraw(cb, 3u, 1u, 0u, 0u);
    return 1;
#else
    (void)handle; (void)slot; (void)gen; (void)tex_slot; (void)tex_gen; (void)depth_slot; (void)depth_gen;
    (void)frame_bytes; (void)frame_len; (void)params_bytes; (void)params_len;
    (void)has_dst; (void)dst_x; (void)dst_y; (void)dst_w; (void)dst_h;
    return 0;
#endif
}

int32_t FLETCH_VK_FN(shader_draw_tex)(
    uint64_t handle, uint32_t slot, uint32_t gen, uint32_t tex_slot, uint32_t tex_gen,
    const uint8_t *frame_bytes, size_t frame_len, const uint8_t *params_bytes, size_t params_len,
    int32_t has_dst, float dst_x, float dst_y, float dst_w, float dst_h
) {
    return FLETCH_VK_FN(shader_draw_tex_depth)(
        handle, slot, gen, tex_slot, tex_gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h
    );
}

int32_t FLETCH_VK_FN(shader_draw)(
    uint64_t handle, uint32_t slot, uint32_t gen,
    const uint8_t *frame_bytes, size_t frame_len, const uint8_t *params_bytes, size_t params_len,
    int32_t has_dst, float dst_x, float dst_y, float dst_w, float dst_h
) {
    return FLETCH_VK_FN(shader_draw_tex)(
        handle, slot, gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h
    );
}

int32_t FLETCH_VK_FN(end_frame)(uint64_t handle) {
    if (handle == 0u) return 0;
    FLETCH_VK_WIN *win = (FLETCH_VK_WIN *)(uintptr_t)handle;
    win->frame_open = 0;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_lost) return 0;
    if (!vk_flush_2d_internal(win)) return 0;
    if (!vk_flush_main_clear(win)) return 0;
    int did_present = 0;
    if (win->vk_ready && win->vk_sc_enabled && win->vk_color_layout != VK_IMAGE_LAYOUT_UNDEFINED &&
        (win->vk_swapchain != VK_NULL_HANDLE || (win->vk_surface != VK_NULL_HANDLE && win->vk_sc_dirty))) {
        if (win->vk_sc_dirty || win->vk_swapchain == VK_NULL_HANDLE) {
            (void)vk_drain_gpu(win);
            if (win->vk_lost) return 0;
            int sc_rc = vk_create_swapchain(win);
            if (sc_rc <= 0) return sc_rc == 0 ? 1 : 0;
        }
        uint32_t fi = win->vk_frame_idx;
        if (win->vk_frames[fi].sem_acq == VK_NULL_HANDLE) {
            VkSemaphoreCreateInfo smci_fix = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
            VkResult sr_fix = vkCreateSemaphore(win->vk_dev, &smci_fix, NULL, &win->vk_frames[fi].sem_acq);
            if (sr_fix != VK_SUCCESS) {
                if (sr_fix == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
                return 0;
            }
        }
        if (!win->vk_frame_recording) {
            if (!vk_wait_frame_fence(win, fi)) return 0;
        }
        uint32_t img_idx = 0u;
        VkResult acq = vkAcquireNextImageKHR(win->vk_dev, win->vk_swapchain, UINT64_MAX, win->vk_frames[fi].sem_acq, VK_NULL_HANDLE, &img_idx);
        if (acq == VK_ERROR_OUT_OF_DATE_KHR) {
            if (win->vk_frame_recording && win->vk_frame_has_cmds) {
                if (!vk_submit_frame_cb(win, VK_NULL_HANDLE, 0u, VK_NULL_HANDLE, 0)) return 0;
            }
            win->vk_sc_dirty = 1;
            return 1;
        }
        if (acq == VK_ERROR_DEVICE_LOST) {
            win->vk_ready = 0;
            win->vk_lost = 1;
            return 0;
        }
        if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR) {
            if (win->vk_frame_recording && win->vk_frame_has_cmds) {
                (void)vk_submit_frame_cb(win, VK_NULL_HANDLE, 0u, VK_NULL_HANDLE, 0);
            }
            win->vk_sc_dirty = 1;
            return 0;
        }
        int subopt = (acq == VK_SUBOPTIMAL_KHR);
        if (img_idx < win->vk_sc_count) {
            // If this swapchain image is still in use by a prior frame, wait only on THAT frame's fence (seq-checked).
            uint64_t prev_seq = win->vk_sc_img_seq[img_idx];
            if (prev_seq != 0u) {
                uint32_t pf = win->vk_sc_img_frame[img_idx];
                if (pf != fi && pf < FLETCH_VK_FRAMES_IN_FLIGHT && win->vk_frames[pf].submitted_seq == prev_seq) {
                    if (!vk_wait_frame_fence(win, pf)) return 0;
                }
            }
            VkCommandBuffer cb = vk_ensure_frame_cb(win);
            if (cb == VK_NULL_HANDLE) {
                (void)vk_recreate_sc_semaphores(win);
                win->vk_sc_dirty = 1;
                return 0;
            }
            vk_end_active_rp(win);
            vk_transition_image(cb, win->vk_color_img, win->vk_color_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            vk_transition_image(cb, win->vk_sc_images[img_idx], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            if (win->vk_sc_fmt == VK_FORMAT_R8G8B8A8_UNORM &&
                win->vk_color_w == win->vk_sc_extent.width &&
                win->vk_color_h == win->vk_sc_extent.height) {
                VkImageCopy cp = {
                    .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
                    .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
                    .extent = { .width = win->vk_color_w, .height = win->vk_color_h, .depth = 1u },
                };
                vkCmdCopyImage(cb, win->vk_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, win->vk_sc_images[img_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &cp);
            } else {
                VkImageBlit blit = {
                    .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
                    .srcOffsets = { { 0, 0, 0 }, { (int32_t)win->vk_color_w, (int32_t)win->vk_color_h, 1 } },
                    .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
                    .dstOffsets = { { 0, 0, 0 }, { (int32_t)win->vk_sc_extent.width, (int32_t)win->vk_sc_extent.height, 1 } },
                };
                VkFilter flt = (win->vk_color_w == win->vk_sc_extent.width && win->vk_color_h == win->vk_sc_extent.height) ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
                vkCmdBlitImage(cb, win->vk_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, win->vk_sc_images[img_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &blit, flt);
            }
            vk_transition_image(cb, win->vk_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            vk_transition_image(cb, win->vk_sc_images[img_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
            win->vk_color_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            win->vk_frame_has_cmds = 1;
            VkSemaphore sig_sem = win->vk_sc_sem_done[img_idx];
            if (!vk_submit_frame_cb(win, win->vk_frames[fi].sem_acq, VK_PIPELINE_STAGE_TRANSFER_BIT, sig_sem, 0)) {
                (void)vk_recreate_sc_semaphores(win);
                win->vk_sc_dirty = 1;
                return 0;
            }
            win->vk_sc_img_frame[img_idx] = fi;
            win->vk_sc_img_seq[img_idx] = win->vk_frames[fi].submitted_seq;
            VkPresentInfoKHR pi = {
                .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                .waitSemaphoreCount = 1u,
                .pWaitSemaphores = &sig_sem,
                .swapchainCount = 1u,
                .pSwapchains = &win->vk_swapchain,
                .pImageIndices = &img_idx,
            };
            VkResult pres = vkQueuePresentKHR(win->vk_queue, &pi);
            if (pres == VK_ERROR_OUT_OF_DATE_KHR) {
                (void)vk_drain_gpu(win);
                int sem_ok = vk_recreate_sc_semaphores(win);
                win->vk_sc_dirty = 1;
                return (!sem_ok || win->vk_lost) ? 0 : 1;
            }
            if (pres == VK_ERROR_DEVICE_LOST) {
                win->vk_ready = 0;
                win->vk_lost = 1;
                return 0;
            }
            if (pres != VK_SUCCESS && pres != VK_SUBOPTIMAL_KHR) {
                (void)vk_drain_gpu(win);
                (void)vk_recreate_sc_semaphores(win);
                win->vk_sc_dirty = 1;
                return 0;
            }
            if (pres == VK_SUBOPTIMAL_KHR || subopt) {
                win->vk_sc_dirty = 1;
            }
            did_present = 1;
        }
    }
    if (!did_present && win->vk_frame_recording && win->vk_frame_has_cmds) {
        if (!vk_submit_frame_cb(win, VK_NULL_HANDLE, 0u, VK_NULL_HANDLE, 0)) return 0;
    }
#endif
    return 1;
}

#endif // FLETCH_VK_IMPL
