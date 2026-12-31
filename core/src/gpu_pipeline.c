/* SPDX-License-Identifier: GPL-3.0-only */
#include "gpu.h"

#include "shaders.h"

static bool create_shader(VulkUIGPU *vk, const uint32_t *code, size_t size,
                          VkShaderModule *m)
{
        VkShaderModuleCreateInfo info = {
                .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                .codeSize = size,
                .pCode = code
        };
        VK_TRY(vk->CreateShaderModule(vk->dev, &info, NULL, m),
               "vkCreateShaderModule");
        return true;
}

static bool create_render_pass(VulkUIGPU *vk, bool resumes, bool stops)
{
        VkAttachmentDescription at = {
                .format = vk->format.format,
                .samples = VK_SAMPLE_COUNT_1_BIT,
                .loadOp = resumes ? VK_ATTACHMENT_LOAD_OP_LOAD :
                                    VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                .initialLayout = resumes ?
                                         VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL :
                                         VK_IMAGE_LAYOUT_UNDEFINED,
                .finalLayout = stops ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL :
                                       VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
        };
        VkAttachmentReference ref = {
                0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
        };
        VkSubpassDescription sub = { .pipelineBindPoint =
                                             VK_PIPELINE_BIND_POINT_GRAPHICS,
                                     .colorAttachmentCount = 1,
                                     .pColorAttachments = &ref };
        /* the same in all of them, for the pipeline to accept any */
        VkSubpassDependency deps[2] = {
                { .srcSubpass = VK_SUBPASS_EXTERNAL,
                  .srcStageMask =
                          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                          VK_PIPELINE_STAGE_TRANSFER_BIT,
                  .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                  .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
                                   VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT },
                { .dstSubpass = VK_SUBPASS_EXTERNAL,
                  .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                  .dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT,
                  .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                  .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT }
        };
        VkRenderPassCreateInfo info = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
                .attachmentCount = 1,
                .pAttachments = &at,
                .subpassCount = 1,
                .pSubpasses = &sub,
                .dependencyCount = 2,
                .pDependencies = deps
        };
        VK_TRY(vk->CreateRenderPass(vk->dev, &info, NULL,
                                    &vk->render_passes[resumes][stops]),
               "vkCreateRenderPass");
        return true;
}

static bool create_layout(VulkUIGPU *vk)
{
        VkDescriptorSetLayoutBinding bind = {
                .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                .descriptorCount = 1,
                .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT
        };
        VkDescriptorSetLayoutCreateInfo dli = {
                .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                .bindingCount = 1,
                .pBindings = &bind
        };
        VkPushConstantRange pc = { VULKUI_PUSH_STAGES, 0, sizeof(VulkUIPush) };
        VkPipelineLayoutCreateInfo pli = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                .setLayoutCount = 1,
                .pSetLayouts = &vk->dsl,
                .pushConstantRangeCount = 1,
                .pPushConstantRanges = &pc
        };

        VK_TRY(vk->CreateDescriptorSetLayout(vk->dev, &dli, NULL, &vk->dsl),
               "vkCreateDescriptorSetLayout");
        VK_TRY(vk->CreatePipelineLayout(vk->dev, &pli, NULL, &vk->layout),
               "vkCreatePipelineLayout");
        return true;
}

static bool create_pipeline(VulkUIGPU *vk, const uint32_t *pixel, size_t size,
                            VkPipeline *pipeline)
{
        VkPipelineShaderStageCreateInfo stages[2] = {
                { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                  .stage = VK_SHADER_STAGE_VERTEX_BIT,
                  .pName = "main" },
                { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                  .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
                  .pName = "main" }
        };
        VkVertexInputBindingDescription binding = {
                0, sizeof(VulkUIVertex), VK_VERTEX_INPUT_RATE_VERTEX
        };
        VkVertexInputAttributeDescription attributes[] = {
                { 0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(VulkUIVertex, x) },
                { 1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(VulkUIVertex, u) },
                { 2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(VulkUIVertex, hw) },
                { 3, 0, VK_FORMAT_R32G32B32A32_SFLOAT,
                  offsetof(VulkUIVertex, radii) },
                { 4, 0, VK_FORMAT_R32G32B32A32_SFLOAT,
                  offsetof(VulkUIVertex, params) },
                { 5, 0, VK_FORMAT_R8G8B8A8_UNORM,
                  offsetof(VulkUIVertex, color) },
                { 6, 0, VK_FORMAT_R32_UINT, offsetof(VulkUIVertex, mode) }
        };
        VkPipelineVertexInputStateCreateInfo vertex_input = {
                .sType =
                        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
                .vertexBindingDescriptionCount = 1,
                .pVertexBindingDescriptions = &binding,
                .vertexAttributeDescriptionCount = 7,
                .pVertexAttributeDescriptions = attributes
        };
        VkPipelineInputAssemblyStateCreateInfo assembly = {
                .sType =
                        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST
        };
        VkPipelineViewportStateCreateInfo viewport = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                .viewportCount = 1,
                .scissorCount = 1
        };
        VkPipelineRasterizationStateCreateInfo raster = {
                .sType =
                        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                .polygonMode = VK_POLYGON_MODE_FILL,
                .cullMode = VK_CULL_MODE_NONE,
                .lineWidth = 1
        };
        VkPipelineMultisampleStateCreateInfo multisample = {
                .sType =
                        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT
        };
        VkPipelineColorBlendAttachmentState blend = {
                .blendEnable = VK_TRUE,
                .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
                .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                .colorBlendOp = VK_BLEND_OP_ADD,
                .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
                .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                .alphaBlendOp = VK_BLEND_OP_ADD,
                .colorWriteMask = 0xf
        };
        VkPipelineColorBlendStateCreateInfo cbs = {
                .sType =
                        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                .attachmentCount = 1,
                .pAttachments = &blend
        };
        VkDynamicState dynamic_states[] = { VK_DYNAMIC_STATE_VIEWPORT,
                                            VK_DYNAMIC_STATE_SCISSOR };
        VkPipelineDynamicStateCreateInfo dynamic = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                .dynamicStateCount = 2,
                .pDynamicStates = dynamic_states
        };
        VkGraphicsPipelineCreateInfo gi = {
                .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                .stageCount = 2,
                .pStages = stages,
                .pVertexInputState = &vertex_input,
                .pInputAssemblyState = &assembly,
                .pViewportState = &viewport,
                .pRasterizationState = &raster,
                .pMultisampleState = &multisample,
                .pColorBlendState = &cbs,
                .pDynamicState = &dynamic
        };
        VkShaderModule sv = VK_NULL_HANDLE, sf = VK_NULL_HANDLE;
        VkResult r = VK_ERROR_UNKNOWN;

        if (create_shader(vk, ui_vert_spv, sizeof ui_vert_spv, &sv) &&
            create_shader(vk, pixel, size, &sf)) {
                stages[0].module = sv;
                stages[1].module = sf;
                gi.layout = vk->layout;
                gi.renderPass = vk->render_passes[0][0];
                r = vk->CreateGraphicsPipelines(vk->dev, VK_NULL_HANDLE, 1, &gi,
                                                NULL, pipeline);
        }
        vk->DestroyShaderModule(vk->dev, sv, NULL);
        vk->DestroyShaderModule(vk->dev, sf, NULL);
        VK_TRY(r, "vkCreateGraphicsPipelines");
        return true;
}

bool vulkui_gpu_create_pipeline(VulkUIGPU *vk)
{
        return create_render_pass(vk, false, false) &&
               create_render_pass(vk, false, true) &&
               create_render_pass(vk, true, false) &&
               create_render_pass(vk, true, true) && create_layout(vk) &&
               create_pipeline(vk, ui_frag_spv, sizeof ui_frag_spv,
                               &vk->pipeline);
}

bool vulkui_gpu_create_glass_pipeline(VulkUIGPU *vk)
{
        return create_pipeline(vk, glass_frag_spv, sizeof glass_frag_spv,
                               &vk->glass_pipeline);
}
