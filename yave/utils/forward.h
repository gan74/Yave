/*******************************
Copyright (c) 2016-2026 Grégoire Angerand

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
**********************************/
#ifndef YAVE_UTILS_FORWARD_H
#define YAVE_UTILS_FORWARD_H

// Auto generated: forward definitions for most non template classes
// TODO: Nested classes will not be declared correctly

namespace yave {
class AABB;
class AccelerationStructure;
class Animation;
class AnimationChannel;
class AssetDependencies;
class AssetLoader;
class AssetLoaderSystem;
class AssetLoadingContext;
class AssetLoadingThreadPool;
class AssetStore;
class AtmosphereComponent;
class BLAS;
class Blueprint;
class BlueprintCompiler;
class BlueprintComponent;
class BlueprintInstance;
class BlueprintNode;
class BlueprintNodeFactory;
class BlueprintStorage;
class BufferBarrier;
class BufferBase;
class BufferMappingBase;
class Camera;
class CmdBufferData;
class CmdBufferFence;
class CmdBufferPool;
class CmdBufferRecorder;
class CmdBufferRecorderBase;
class CmdBufferRegion;
class CmdQueue;
class CmdTimestampPool;
class ComponentSubscriptionsBase;
class ComputeCapableCmdBufferRecorder;
class ComputeCmdBufferRecorder;
class ComputeProgram;
class DebugUtils;
class DebugValues;
class Descriptor;
class DescriptorArray;
class DescriptorLayoutAllocator;
class DescriptorSetProxy;
class DeviceMemory;
class DeviceMemoryView;
class DeviceResources;
class DiagnosticCheckpoints;
class DirectDraw;
class DirectDrawPrimitive;
class DirectionalLightComponent;
class EcsScene;
class EventHandler;
class FileSystemModel;
class FolderAssetStore;
class FolderFileSystemModel;
class FrameGraph;
class FrameGraphComputePassBuilder;
class FrameGraphDescriptorBinding;
class FrameGraphFrameResources;
class FrameGraphPass;
class FrameGraphPassBuilder;
class FrameGraphPassBuilderBase;
class FrameGraphPersistentResourceId;
class FrameGraphRegion;
class FrameGraphResourceId;
class FrameGraphResourcePool;
class Framebuffer;
class Frustum;
class GenericAssetPtr;
class GraphicPipeline;
class IBLProbe;
class ImageBarrier;
class ImageBase;
class ImageData;
class ImageFormat;
class InlineDescriptor;
class Instance;
class JoltPhysicsSystem;
class KeyCombination;
class LifetimeManager;
class LoaderBase;
class LoadingJob;
class LocalFileSystemModel;
class LocalLightBase;
class ManagedDescriptorArray;
class Material;
class MaterialAllocator;
class MaterialCompiler;
class MaterialData;
class MaterialDrawData;
class MaterialTemplate;
class MaterialTemplateData;
class MeshAllocator;
class MeshData;
class MeshDrawData;
class MeshVertexStreams;
class PhysicalDevice;
class PointLightComponent;
class RaytracingProgram;
class RenderPass;
class RenderPassRecorder;
class RendererBase;
class ResourceFence;
class RigidBodyComponent;
class Sampler;
class Scene;
class SceneSystem;
class SceneView;
class ScriptBindingError;
class ScriptBindings;
class ScriptBytecode;
class ScriptInstance;
class ScriptVM;
class ScriptValue;
class SearchableFileSystemModel;
class ShaderModuleBase;
class ShaderProgram;
class ShaderProgramBase;
class SimpleScene;
class Skeleton;
class SkeletonInstance;
class SkinnedMeshComponent;
class SkinnedMeshRenderer;
class SkyLightComponent;
class SpirVData;
class SpotLightComponent;
class StaticMesh;
class StaticMeshComponent;
class StaticMeshRenderer;
class SubBufferBase;
class Swapchain;
class SwapchainImage;
class TLAS;
class TextureLibrary;
class TimeSystem;
class Timeline;
class TimelineFence;
class TransferCmdBufferRecorder;
class TransformManager;
class TransformableComponent;
class TransientBuffer;
class TransientMipViewContainer;
class TriggerSystem;
class Window;
struct AOPass;
struct AOSettings;
struct AmbientPass;
struct AssetData;
struct AssetDesc;
struct AssetId;
struct AtmosphereObject;
struct AtmospherePass;
struct Attachment;
struct Attribute;
struct BilateralUpsamplePass;
struct BilateralUpsampleSettings;
struct BloomPass;
struct BloomSettings;
struct BlueprintContext;
struct BlueprintError;
struct BlueprintExec;
struct BlueprintInstruction;
struct BlueprintLink;
struct BlueprintParamType;
struct BlueprintPin;
struct BlurPass;
struct BlurSettings;
struct Bone;
struct BoneTransform;
struct BufferCopyInfo;
struct BufferCreateInfo;
struct BufferData;
struct CameraBufferPass;
struct Cell;
struct DefaultRenderer;
struct DenoisePass;
struct DenoiseSettings;
struct DeviceProperties;
struct DirectVertex;
struct DownsamplePass;
struct EmptyResource;
struct EnclosingSphere;
struct Entry;
struct EntryInfo;
struct EntryPoint;
struct ExposurePass;
struct ForwardPass;
struct FrameGraphBufferId;
struct FrameGraphImageId;
struct FrameGraphMutableBufferId;
struct FrameGraphMutableImageId;
struct FrameGraphMutableResourceId;
struct FrameGraphMutableVolumeId;
struct FrameGraphVolumeId;
struct FrameSyncObjects;
struct FrameToken;
struct FreeBlock;
struct FullVertex;
struct GBufferPass;
struct Hasher;
struct IdBufferPass;
struct ImageClearInfo;
struct ImageCopyInfo;
struct ImageCreateInfo;
struct InlineStorage;
struct InstanceParams;
struct JitterSettings;
struct KeyEqual;
struct KeyHash;
struct Level;
struct LightClusterPass;
struct LightingPass;
struct LightingSettings;
struct LoadableComponentTypeInfo;
struct MeshDrawBuffers;
struct MeshDrawCommand;
struct MeshTriangleData;
struct Mip;
struct Monitor;
struct ObjectData;
struct ObjectIndices;
struct OnCollide;
struct OnTick;
struct PackedVertex;
struct RTGIPass;
struct RTGISettings;
struct Region;
struct RenderContext;
struct RendererSettings;
struct ResourceCreateInfo;
struct ResourceUsageInfo;
struct SceneRenderSubPass;
struct SceneVisibility;
struct SceneVisibilitySubPass;
struct ScriptComponentApi;
struct ScriptContext;
struct ScriptError;
struct ShadowMapPass;
struct ShadowMapSettings;
struct SkinWeights;
struct SkinnedMeshObject;
struct TAAPass;
struct TAASettings;
struct TimedZone;
struct ToneMappingPass;
struct ToneMappingSettings;
struct TransformData;
struct TransformableSceneObjectData;
struct Viewport;
struct Zone;
}


namespace yave::detail {
class AssetPtrDataBase;
struct VkStructInitializer;
}


namespace yave::ecs {
class ComponentBoxBase;
class ComponentContainerBase;
class ComponentInspector;
class ComponentMatrix;
class EntityGroupProvider;
class EntityId;
class EntityPool;
class EntityPrefab;
class EntityWorld;
class SparseIdSet;
class SparseIdSetBase;
class System;
class SystemJobHandle;
class SystemManager;
class SystemScheduler;
class TickId;
class TriggerHandler;
class TriggerManager;
class TriggerQueueBase;
class TriggerSubscriber;
struct ComponentAccess;
struct ComponentReturnPolicy;
struct ComponentRuntimeInfo;
struct Entity;
struct Event;
struct FirstTime;
struct IdComponentReturnPolicy;
struct RegisterComponentTag;
struct Schedule;
struct SparseElement;
struct Task;
struct TaskNode;
}


#endif // YAVE_UTILS_FORWARD_H