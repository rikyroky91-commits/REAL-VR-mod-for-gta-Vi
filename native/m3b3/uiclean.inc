/* uiclean.inc - the game's UI out of the ring image, right after the copy-in and before the generator and the eye pairs
 * read it (included by loop_label_inline.inc after vr.inc). What the eye pass draws again in view (the HUD's side strips
 * and the subtitles, vrstereo.comp hud_at) and the crosshair the hand's ray replaces used to be covered in the finished
 * eye pictures; the generated ones carried them somewhere else by then, so their shapes stayed (owner 2026-12-30). Only
 * the headset's pictures: the TV shows the game's own buffers. /data/truevr/ps5-fg-vr-uiclean-off (live) leaves it out.
 * The ring images were made without the storage usage; the driver writes one image descriptor for both uses (2D, tiled
 * 64KB_R_X, RGBA8), as it does for the output images. */
#include "uiclean_spv.h"
#define UC_OFF_FLAG TRUEVR_DIR "ps5-fg-vr-uiclean-off"
static VkPipeline g_uc_pipe = VK_NULL_HANDLE;
static VkPipelineLayout g_uc_layout = VK_NULL_HANDLE;
static VkDescriptorSet g_uc_set[3] = {};
static VkBuffer g_uc_marks = VK_NULL_HANDLE;
#define UC_MARKS_BYTES (960u * 540u * 4u)
static volatile bool g_uc_on = true;
static uint64_t g_uc_blocks = 0;
static uint32_t *g_uc_votes = nullptr; /* 4 slots of {pairs, seen}: uiclean.comp's count of the layer's own shapes */
static VkBuffer g_uc_votes_buf = VK_NULL_HANDLE;
#define UC_HIDE_OFF_FLAG TRUEVR_DIR "ps5-fg-vr-uihide-off" /* the UI stays in the game's composite, and is filled in here */

/* IS THE GAME'S UI STILL IN ITS PICTURES (dcbprobe.inc uihide)? TRY: the composite's descriptor is blanked, the fill goes on;
 * 20 pictures in a row without the UI's shapes and it is LIVE: no fill, the eye pass draws the layer whole. Shapes seen again
 * in two pictures of LIVE: back to TRY. Never clean for 90 pictures with something to see, or three falls: OFF for the
 * session, the fill as before. Pictures with next to no UI say nothing */
enum { UH_OFF, UH_TRY, UH_LIVE };
static int g_uh = UH_TRY;
static uint32_t g_uh_clean = 0, g_uh_seen = 0, g_uh_falls = 0;
static void uihide_step(uint32_t pairs, uint32_t seen, bool want)
{
    static uint32_t s_wait = 0;
    if (g_uh == UH_OFF || !want)
    {
        g_uihide_on = false;
        g_vr_ui_apart = false;
        g_uh_clean = g_uh_seen = 0, s_wait = 0;
        if (g_uh == UH_LIVE)
            g_uh = UH_TRY;
        return;
    }
    if (!g_uihide_on)
    {
        g_uihide_on = true;
        s_wait = 12u; /* the pictures already on their way */
        return;
    }
    if (s_wait)
    {
        s_wait--;
        g_vr_ui_apart = true; /* the eye pass draws the whole layer from here on: a prompt too small to judge by must not
                               * be missing meanwhile. Until it is LIVE one still in the picture shows twice, for a moment */
        return;
    }
    static uint32_t s_pairs = 0, s_hits = 0;
    s_pairs += pairs, s_hits += seen;
    if (s_pairs < 24u)
        return;
    pairs = s_pairs, seen = s_hits, s_pairs = s_hits = 0;
    const bool there = seen * 2u > pairs;
    if (g_uh == UH_TRY)
    {
        g_uh_clean = there ? 0u : g_uh_clean + 1u;
        g_uh_seen += there ? 1u : 0u;
        if (g_uh_clean >= 20u)
        {
            g_uh = UH_LIVE, g_uh_seen = 0;
            flog(VR_LOG, "ui apart: the game's pictures come without its UI (%u descriptors blanked, %u us a flip): no fill, the layer "
                 "is drawn by the eye pass\n", (unsigned)g_uihide_writes, (unsigned)g_uihide_us);
        }
        else if (g_uh_seen >= 90u)
        {
            g_uh = UH_OFF;
            g_vr_ui_apart = false;
            flog(VR_LOG, "ui apart: NOT possible here - the UI is still in the pictures (%u descriptors blanked, %u of %u shapes seen): "
                 "filled in as before\n", (unsigned)g_uihide_writes, (unsigned)seen, (unsigned)pairs);
        }
        return;
    }
    g_uh_seen = there ? g_uh_seen + 1u : 0u;
    if (g_uh_seen >= 2u)
    {
        g_uh = ++g_uh_falls >= 3u ? UH_OFF : UH_TRY;
        g_vr_ui_apart = g_uh == UH_TRY;
        g_uh_clean = g_uh_seen = 0;
        flog(VR_LOG, "ui apart: the UI is back in the pictures (%u of %u shapes), fall %u%s\n", (unsigned)seen, (unsigned)pairs,
             (unsigned)g_uh_falls, g_uh == UH_OFF ? ": filled in from now on" : "");
    }
}

static void uiclean_init(VkDevice device, VmaAllocator allocator)
{
    g_uc_on = !sw_on(UC_OFF_FLAG);
    if (!g_vr_ui_view || !g_backend || !g_fg_sampler)
    {
        flog(VR_LOG, "ui clean: not set up (no UI view, ring or sampler)\n");
        return;
    }
    VkShaderModuleCreateInfo smi = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    smi.codeSize = g_uiclean_spv_words * 4;
    smi.pCode = g_uiclean_spv;
    VkShaderModule module = VK_NULL_HANDLE;
    VkResult r = vkCreateShaderModule(device, &smi, nullptr, &module);
    if (r == VK_SUCCESS && !(g_uc_marks = fg_buffer(allocator, UC_MARKS_BYTES, false, nullptr)))
        r = VK_ERROR_OUT_OF_DEVICE_MEMORY;
    if (r == VK_SUCCESS && (!(g_uc_votes_buf = fg_buffer(allocator, 32u, true, (void **)&g_uc_votes)) || !g_uc_votes))
        r = VK_ERROR_OUT_OF_DEVICE_MEMORY;
    if (g_uc_votes)
        memset(g_uc_votes, 0, 32u);
    VkDescriptorSetLayoutBinding b[4] = {};
    for (uint32_t i = 0; i < 4; i++)
    {
        b[i].binding = i;
        b[i].descriptorType = i == 0   ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
                              : i == 1 ? VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER
                                       : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        b[i].descriptorCount = 1;
        b[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    VkDescriptorSetLayoutCreateInfo lci = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    lci.bindingCount = 4;
    lci.pBindings = b;
    VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
    if (r == VK_SUCCESS)
        r = vkCreateDescriptorSetLayout(device, &lci, nullptr, &dsl);
    VkPushConstantRange pcr = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 28};
    VkPipelineLayoutCreateInfo pci = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pci.setLayoutCount = 1;
    pci.pSetLayouts = &dsl;
    pci.pushConstantRangeCount = 1;
    pci.pPushConstantRanges = &pcr;
    if (r == VK_SUCCESS)
        r = vkCreatePipelineLayout(device, &pci, nullptr, &g_uc_layout);
    VkComputePipelineCreateInfo cpi = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    cpi.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpi.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cpi.stage.module = module;
    cpi.stage.pName = "main";
    cpi.layout = g_uc_layout;
    cpi.basePipelineIndex = -1;
    VkPipeline pipe = VK_NULL_HANDLE;
    if (r == VK_SUCCESS)
        r = vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &cpi, nullptr, &pipe);
    VkDescriptorPoolSize ps[3] = {{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 3},
                                  {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 3},
                                  {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 6}};
    VkDescriptorPoolCreateInfo dpi = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = 3;
    dpi.poolSizeCount = 3;
    dpi.pPoolSizes = ps;
    VkDescriptorPool pool = VK_NULL_HANDLE;
    if (r == VK_SUCCESS)
        r = vkCreateDescriptorPool(device, &dpi, nullptr, &pool);
    for (uint32_t i = 0; r == VK_SUCCESS && i < 3u; i++)
    {
        VkDescriptorSetAllocateInfo ai = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ai.descriptorPool = pool;
        ai.descriptorSetCount = 1;
        ai.pSetLayouts = &dsl;
        r = vkAllocateDescriptorSets(device, &ai, &g_uc_set[i]);
        if (r != VK_SUCCESS)
            break;
        fg_writer w;
        w.begin(g_uc_set[i]);
        w.image(VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, g_backend->FrameView((uint64_t)i));
        w.image(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, g_vr_ui_view, g_fg_sampler);
        w.buffer(g_uc_marks, UC_MARKS_BYTES);
        w.buffer(g_uc_votes_buf, 32u);
        w.commit(device);
    }
    if (module != VK_NULL_HANDLE)
        vkDestroyShaderModule(device, module, nullptr);
    if (r == VK_SUCCESS)
        g_uc_pipe = pipe;
    flog(VR_LOG, "ui clean: %s (%d), %s\n", g_uc_pipe ? "ready" : "UNAVAILABLE - the crosshair and the HUD stay in the picture",
         (int)r, g_uc_on ? "on" : "off (" UC_OFF_FLAG ")");
}

/* after the copy-in of ring image `ring` (frame count % 3). What is drawn again or replaced comes from the block before
 * (g_vr_uc_hud, g_vr_uc_reticle: vr.inc), a frame's difference at most */
static void uiclean_record(VkCommandBuffer cmd, int ring)
{
    static uint32_t s_run = 0; /* blocks in a row whose picture has no UI */
    const bool can = g_uc_pipe && g_uc_on && ring >= 0 && ring <= 2 && g_vr_ui_mapped && !g_vr_paused;
    if (!can)
        uihide_step(0u, 0u, false);
    if (!can || (!g_uihide_on && g_uh == UH_OFF && !g_vr_uc_hud && !g_vr_uc_reticle))
    {
        s_run = 0, g_fg_no_hud = false;
        return;
    }
    s_run = g_uh == UH_LIVE || g_vr_uc_hud ? s_run + 1u : 0u;
    g_fg_no_hud = s_run >= 2u; /* A and B both */
    vr_ui_take(); /* a new UI-layer descriptor, before this block's first use of it */
    struct
    {
        int32_t x, y, w, h;
        uint32_t hdr, seq, mode;
    } rc[4] = {{0, 0, 720, 2160}, {2960, 0, 880, 2160}, {720, 1700, 2240, 460}, {1720, 880, 400, 400}};
    const uint32_t seq = (uint32_t)(++g_uc_blocks) + 8u; /* the marks start as zeroes or as nothing in particular */
    { /* the count of four blocks ago, its slot this one's now */
        volatile uint32_t *const v = g_uc_votes + 2u * (seq & 3u);
        ps5vk_flush_cpu_cache(g_uc_votes, 32u);
        const uint32_t pairs = v[0], seen = v[1];
        v[0] = v[1] = 0u;
        ps5vk_flush_cpu_cache(g_uc_votes, 32u);
        uihide_step(pairs, seen, !sw_on(UC_HIDE_OFF_FLAG) && !g_uiauto_off);
    }
    const bool apart = g_uh == UH_LIVE;
    VkMemoryBarrier mb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_uc_pipe);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_uc_layout, 0, 1, &g_uc_set[ring], 0, nullptr);
    for (uint32_t pass = 0; pass < (apart ? 1u : 2u); pass++) /* apart: nothing to fill, only the look at the picture */
    {
        for (uint32_t i = 0; i < 4u; i++)
        {
            if (!(i < 3u ? g_vr_uc_hud : g_vr_uc_reticle) && !(pass == 0u && i < 3u && g_uihide_on))
                continue;
            rc[i].hdr = g_fg_hdr ? 1u : 0u;
            rc[i].seq = seq;
            rc[i].mode = pass | (i << 4);
            vkCmdPushConstants(cmd, g_uc_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(rc[i]), &rc[i]);
            vkCmdDispatch(cmd, ((uint32_t)rc[i].w + 31u) / 32u, ((uint32_t)rc[i].h + 31u) / 32u, 1); /* 8x8 threads, 4x4 px each */
            g_blk_dispatches++;
        }
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &mb, 0,
                             nullptr, 0, nullptr);
    }
    blk_stage(BLK_COPYIN);
    if (g_uc_blocks == 1u)
        flog(VR_LOG, "ui clean: the first block (HUD %d, crosshair %d, %s)\n", g_vr_uc_hud ? 1 : 0, g_vr_uc_reticle ? 1 : 0,
             g_fg_hdr ? "10-bit" : "8-bit");
}
