#pragma once
#include <vector>
#include "Handle.h"
#include "CommandBuffer.h"
#include "Common.h"
#include <functional>
#include <mutex>
#include <source_location>
#include <string>
#include <string_view>

namespace Rdn
{
	struct DeviceConfig
	{
	public:
		void* WindowHandle = nullptr;
		std::vector<const char*> InstanceExtensions;
		DeviceCapability RequiredCapabilities = DeviceCapability::None;
		uint32_t FramesInFlight = 2;
		bool EnableValidation = true;
	};

	struct DeviceProperties
	{
		std::string Name;
		std::string Driver;
		uint32_t ApiVersion = 0;
		uint32_t VendorId = 0;
		uint32_t DeviceId = 0;
		bool Integrated = false;
		bool Discrete = false;
		uint32_t ShaderUnits = 0;
		uint64_t DeviceLocalMemory = 0;
		uint64_t MinUniformBufferOffsetAlignment = 1;
		uint64_t MinStorageBufferOffsetAlignment = 1;
		uint64_t MinAccelerationStructureScratchOffsetAlignment = 1;
		uint32_t ShaderGroupHandleSize = 0;
		uint32_t ShaderGroupHandleAlignment = 1;
		uint32_t ShaderGroupBaseAlignment = 1;
		bool TextureCompressionBC = false;
		bool SamplerAnisotropy = false;
		float MaxSamplerAnisotropy = 1.0f;
		bool Timestamps = false;
		float TimestampPeriod = 0.0f;
	};

	class Device
	{
	public:
		Device(const DeviceConfig& config);
		~Device();
		Device(const Device&) = delete;
		Device& operator=(const Device&) = delete;

		void WaitIdle();

		InstanceHandle GetInstance() { return m_Instance; }
		PhysicalDeviceHandle GetPhysicalDevice() { return m_PhysicalDevice; }
		SurfaceHandle GetSurface() { return m_Surface; }
		DeviceHandle GetLogicalDevice() { return m_LogicalDevice; }

		QueueContext& GetGraphicsQueueContext() { return m_GraphicsQueue; }
		QueueContext& GetPresentQueueContext() { return *m_PresentQueue; }
		uint32_t GetFramesInFlightCount() { return m_FramesInFlight; }
		const DeviceProperties& GetProperties() const { return m_Properties; }
		bool IsDebugUtilsEnabled() const { return m_DebugUtilsEnabled; }
		bool IsExtensionEnabled(std::string_view extension) const;
		bool Supports(DeviceCapability capability) const { return (m_Capabilities & capability) == capability; }
		void Require(DeviceCapability capability, std::string_view user, std::source_location location = std::source_location::current()) const;

		void ImmediateSubmit(std::function<void(CommandBuffer&)> fn);

	private:

		InstanceHandle m_Instance;
		DebugUtilsMessengerHandle m_DebugUtilsMessenger;
		PhysicalDeviceHandle m_PhysicalDevice;
		SurfaceHandle m_Surface;
		DeviceHandle m_LogicalDevice;

		DeviceProperties m_Properties;
		std::vector<std::string> m_EnabledExtensions;
		DeviceCapability m_Capabilities = DeviceCapability::None;
		uint32_t m_FramesInFlight;
		bool m_DebugUtilsEnabled = false;

		QueueContext m_GraphicsQueue;
		QueueContext m_SeparatePresentQueue;
		QueueContext* m_PresentQueue = &m_GraphicsQueue;

		std::mutex m_ImmediateMutex;
		CommandPoolHandle m_ImmediateCmdPool;
		CommandBufferHandle m_ImmediateCmd;
		FenceHandle m_ImmediateFence;
	};
}
