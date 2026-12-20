#include "SlangHelper.h"

#include <slang.h>
#include <slang-com-ptr.h>

#include "Allocator/FrameAllocator.h"
#include "Checker.h"
#include "Engine.h"
#include "GAPI_Shader.h"
#include "Platform/FileSystem.h"

using Slang::ComPtr;

namespace cube
{
    struct SlangHelperPrivate
    {
        static const Character* GetErrorCodeString(Int32 result);

        static void Initialize();
        static void Shutdown();

        static Blob Compile(const gapi::ShaderCreateInfo& info, const SlangCompileOptions& options, gapi::ShaderCompileResult& compileResult, gapi::ShaderReflection* pReflection);
        static void GetReflection(const gapi::ShaderCreateInfo& info, ComPtr<slang::IComponentType> program, gapi::ShaderReflection& outReflection);

        static ComPtr<slang::IGlobalSession> mGlobalSession;
        static AnsiString mShaderSearchPath;
    };
    ComPtr<slang::IGlobalSession> SlangHelperPrivate::mGlobalSession;
    AnsiString SlangHelperPrivate::mShaderSearchPath;

    const Character* SlangHelperPrivate::GetErrorCodeString(Int32 result)
    {
#define RETURN_IF_MATCH(value) \
    if (result == value) \
    { \
        return CUBE_T(#value); \
    } \

        RETURN_IF_MATCH(SLANG_FAIL);
        RETURN_IF_MATCH(SLANG_E_NOT_IMPLEMENTED);
        RETURN_IF_MATCH(SLANG_E_NO_INTERFACE);
        RETURN_IF_MATCH(SLANG_E_ABORT);
        RETURN_IF_MATCH(SLANG_E_INVALID_HANDLE);
        RETURN_IF_MATCH(SLANG_E_INVALID_ARG);
        RETURN_IF_MATCH(SLANG_E_OUT_OF_MEMORY);

        RETURN_IF_MATCH(SLANG_E_BUFFER_TOO_SMALL);
        RETURN_IF_MATCH(SLANG_E_UNINITIALIZED);
        RETURN_IF_MATCH(SLANG_E_PENDING);
        RETURN_IF_MATCH(SLANG_E_CANNOT_OPEN);
        RETURN_IF_MATCH(SLANG_E_NOT_FOUND);
        RETURN_IF_MATCH(SLANG_E_INTERNAL_FAIL);
        RETURN_IF_MATCH(SLANG_E_NOT_AVAILABLE);
        RETURN_IF_MATCH(SLANG_E_TIME_OUT);

        return CUBE_T("Unknown");

#undef RETURN_IF_MATCH
    }

#if CUBE_USE_CHECK

#define CUBE_SLANG_CHECK(expr) \
    { \
        SlangResult res = expr; \
        if (res != SLANG_OK) \
        { \
            cube::Checker::ProcessFailedCheckFormatting(__FILE__, __LINE__, CUBE_T(#expr), CUBE_T("Slang check failed! ({0})"), SlangHelperPrivate::GetErrorCodeString(res)); \
        } \
    }

#define CUBE_SLANG_CHECK_DIAGNOSTIC(blob) \
    { \
        if (blob) \
        { \
            cube::Checker::ProcessFailedCheckFormatting(__FILE__, __LINE__, CUBE_T("diagnosticBlob != nullptr"), CUBE_T("Slang check failed!\n\t({0})"), (const char*)blob->getBufferPointer()); \
        } \
    }

#else

#define CUBE_SLANG_CHECK(expr) expr
#define CUBE_SLANG_CHECK_DIAGNOSTIC(blob) blob

#endif // CUBE_USE_CHECK

    void SlangHelperPrivate::Initialize()
    {
        CUBE_SLANG_CHECK(slang::createGlobalSession(mGlobalSession.writeRef()));

        mShaderSearchPath = Engine::GetShaderDirectoryPath().ToAnsiString();
    }

    void SlangHelperPrivate::Shutdown()
    {
        mGlobalSession = nullptr;
    }

    Blob SlangHelperPrivate::Compile(const gapi::ShaderCreateInfo& info, const SlangCompileOptions& options, gapi::ShaderCompileResult& compileResult, gapi::ShaderReflection* pReflection)
    {
        compileResult.Reset();
        ComPtr<slang::IBlob> diagnosticBlob;

        FrameAllocationScope scope;

        slang::TargetDesc targetDesc = {
            .profile = mGlobalSession->findProfile(options.profile)
        };
        switch (options.target)
        {
        case gapi::ShaderLanguage::HLSL:
            targetDesc.format = SLANG_HLSL;
            break;
        case gapi::ShaderLanguage::GLSL:
            targetDesc.format = SLANG_GLSL;
            break;
        case gapi::ShaderLanguage::DXIL:
            targetDesc.format = SLANG_DXIL;
            break;
        case gapi::ShaderLanguage::SPIRV:
            targetDesc.format = SLANG_SPIRV;
            break;
        case gapi::ShaderLanguage::Metal:
            targetDesc.format = SLANG_METAL;
            break;
        case gapi::ShaderLanguage::MetalLib:
            targetDesc.format = SLANG_METAL_LIB;
            break;
        default:
            CHECK_FORMAT(false, "Not supported shader target type");
            break;
        }

        FrameVector<slang::PreprocessorMacroDesc> macros;
        macros.push_back({
            .name = "CUBE_SLANG_HLSL",
            .value = (options.target == gapi::ShaderLanguage::HLSL || options.target == gapi::ShaderLanguage::DXIL) ? "1" : "0"
        });
        macros.push_back({
            .name = "CUBE_SLANG_METAL",
            .value = (options.target == gapi::ShaderLanguage::Metal || options.target == gapi::ShaderLanguage::MetalLib) ? "1" : "0"
        });
        for (const gapi::PreprocessorDefine& define : info.preprocessorDefines)
        {
            macros.push_back({
                .name = define.name.data(),
                .value = define.value.data()
            });
        }

        FrameVector<slang::CompilerOptionEntry> compilerOptions;
        if (options.withDebugSymbol)
        {
            compilerOptions.push_back({
                .name = slang::CompilerOptionName::DebugInformation,
                .value = {
                    .intValue0 = SLANG_DEBUG_INFO_LEVEL_MAXIMAL
                },
            });
            compilerOptions.push_back({
                .name = slang::CompilerOptionName::Optimization,
                .value = {
                    .intValue0 = SLANG_OPTIMIZATION_LEVEL_NONE
                },
            });
        }
        compilerOptions.push_back({
            .name = slang::CompilerOptionName::VulkanUseEntryPointName,
            .value = {
                .intValue0 = 1
            },
        });

        const char* shaderRootDirPath_CStr = mShaderSearchPath.c_str();
        const slang::SessionDesc sessionDesc = {
            .targets = &targetDesc,
            .targetCount = 1,
            .searchPaths = &shaderRootDirPath_CStr,
            .searchPathCount = 1,
            .preprocessorMacros = macros.data(),
            .preprocessorMacroCount = static_cast<Uint32>(macros.size()),
            .compilerOptionEntries = compilerOptions.data(),
            .compilerOptionEntryCount = static_cast<Uint32>(compilerOptions.size())
        };

        ComPtr<slang::ISession> session;
        CUBE_SLANG_CHECK(mGlobalSession->createSession(sessionDesc, session.writeRef()));

        FrameVector<slang::IComponentType*> componentTypes;

        // Load modules
        for (const auto& shaderCodeInfo : info.shaderCodeInfos)
        {
            FrameAnsiString name = String_Convert<FrameAnsiString>(shaderCodeInfo.path.GetFileName());
            AnsiString path = shaderCodeInfo.path.ToAnsiString();
            FrameAnsiString source;
            {
                source.resize(shaderCodeInfo.code.GetSize() + 1);
                memcpy(source.data(), shaderCodeInfo.code.GetData(), shaderCodeInfo.code.GetSize());
                source.back() = '\0';
            }

            slang::IModule* module = session->loadModuleFromSourceString(name.c_str(), path.c_str(), source.c_str(), diagnosticBlob.writeRef());
            if (module)
            {
                if (diagnosticBlob)
                {
                    compileResult.AddWarning(Format<FrameString>(CUBE_T("Warning about compiling Slang shader.\n\n{0}\n"), (const char*)diagnosticBlob->getBufferPointer()));
                }

                componentTypes.push_back(module);

                // Create entry point
                ComPtr<slang::IEntryPoint> entryPoint;
                module->findEntryPointByName(info.entryPoint.data(), entryPoint.writeRef());
                if (entryPoint)
                {
                    componentTypes.push_back(entryPoint);
                }
            }
            else
            {
                if (diagnosticBlob)
                {
                    compileResult.AddError(Format<FrameString>(CUBE_T("Failed to compile Slang shader!\n\n{0}\n"), (const char*)diagnosticBlob->getBufferPointer()));
                }
            }
        }

        if (!compileResult.error.empty())
        {
            return {};
        }

        // Check the composition
        ComPtr<slang::IComponentType> composedProgram;
        SlangResult slangRes = session->createCompositeComponentType(componentTypes.data(), componentTypes.size(), composedProgram.writeRef(), diagnosticBlob.writeRef());
        if (slangRes != SLANG_OK)
        {
            compileResult.AddError(Format<FrameString>(CUBE_T("Failed to composite the components! ({0})"), GetErrorCodeString(slangRes)));
            if (diagnosticBlob)
            {
                compileResult.AddError(Format<FrameString>(CUBE_T("\n{0}\n"), (const char*)diagnosticBlob->getBufferPointer()), false);
            }
            return {};
        }
        else if (diagnosticBlob)
        {
            compileResult.AddWarning(Format<FrameString>(CUBE_T("Warning about compositing the components.\n\n{0}\n"), (const char*)diagnosticBlob->getBufferPointer()));
        }

        // Link
        ComPtr<slang::IComponentType> linkedProgram;
        slangRes = composedProgram->link(linkedProgram.writeRef(), diagnosticBlob.writeRef());
        if (slangRes != SLANG_OK)
        {
            compileResult.AddError(Format<FrameString>(CUBE_T("Failed to link the program! ({0})"), GetErrorCodeString(slangRes)));
            if (diagnosticBlob)
            {
                compileResult.AddError(Format<FrameString>(CUBE_T("\n{0}\n"), (const char*)diagnosticBlob->getBufferPointer()), false);
            }
            return {};
        }
        else if (diagnosticBlob)
        {
            compileResult.AddWarning(Format<FrameString>(CUBE_T("Warning about linking the program.\n\n{0}\n"), (const char*)diagnosticBlob->getBufferPointer()));
        }

        // Compile the code
        ComPtr<slang::IBlob> code;
        slangRes = linkedProgram->getEntryPointCode(0, 0, code.writeRef(), diagnosticBlob.writeRef());
        if (slangRes != SLANG_OK)
        {
            compileResult.AddError(Format<FrameString>(CUBE_T("Failed to get the code! ({0})"), GetErrorCodeString(slangRes)));
            if (diagnosticBlob)
            {
                compileResult.AddError(Format<FrameString>(CUBE_T("\n{0}\n"), (const char*)diagnosticBlob->getBufferPointer()), false);
            }
            return {};
        }
        else if (diagnosticBlob)
        {
            compileResult.AddWarning(Format<FrameString>(CUBE_T("Warning about getting the code.\n\n{0}\n"), (const char*)diagnosticBlob->getBufferPointer()));
        }

        Blob resBlob((Byte*)code->getBufferPointer(), code->getBufferSize());

        compileResult.isSuccess = true;

        // Collect dependency file paths from all loaded modules.
        {
            SlangInt moduleCount = session->getLoadedModuleCount();
            for (SlangInt moduleIndex = 0; moduleIndex < moduleCount; ++moduleIndex)
            {
                slang::IModule* loadedModule = session->getLoadedModule(moduleIndex);
                SlangInt32 dependencyFileCount = loadedModule->getDependencyFileCount();
                for (SlangInt32 i = 0; i < dependencyFileCount; ++i)
                {
                    const char* dependencyFilePathStr = loadedModule->getDependencyFilePath(i);
                    if (dependencyFilePathStr && dependencyFilePathStr[0] != '\0')
                    {
                        platform::FilePath dependencyFilePath(dependencyFilePathStr);
                        // Deduplicate
                        bool isExisted = false;
                        for (const platform::FilePath& existing : compileResult.dependencyFilePaths)
                        {
                            if (existing == dependencyFilePath)
                            {
                                isExisted = true;
                                break;
                            }
                        }
                        if (!isExisted)
                        {
                            compileResult.dependencyFilePaths.push_back(std::move(dependencyFilePath));
                        }
                    }
                }
            }
        }

        if (pReflection)
        {
            GetReflection(info, linkedProgram, *pReflection);
        }

        return resBlob;
    }

    void SlangHelperPrivate::GetReflection(const gapi::ShaderCreateInfo& info, ComPtr<slang::IComponentType> program, gapi::ShaderReflection& outReflection)
    {
        using namespace slang;

        outReflection.blocks.clear();

        ProgramLayout* layout = program->getLayout();

        EntryPointReflection* entryPoint = layout->findEntryPointByName(info.entryPoint.data());
        SlangUInt threadGroupSize[3];
        entryPoint->getComputeThreadGroupSize(3, threadGroupSize);
        outReflection.name = String_Convert<String>(entryPoint->getName());
        outReflection.threadGroupSizeX = threadGroupSize[0];
        outReflection.threadGroupSizeY = threadGroupSize[1];
        outReflection.threadGroupSizeZ = threadGroupSize[2];

        auto ProcessParameterBlock = [&](VariableLayoutReflection* blockVariableLayout, Uint32 bindingOffset)
        {
            TypeLayoutReflection* blockTypeLayout = blockVariableLayout->getTypeLayout();

            if (blockTypeLayout->getKind() == TypeReflection::Kind::ParameterBlock)
            {
                TypeLayoutReflection* parameterTypeLayout = blockTypeLayout->getElementTypeLayout();
                VariableLayoutReflection* parameterVariableLayout = blockTypeLayout->getElementVarLayout();

                const char* parameterTypeName = parameterTypeLayout->getName();
                Uint32 index = blockVariableLayout->getBindingIndex() + bindingOffset;
                gapi::ShaderParameterBlockReflection& outBlockReflection = outReflection.blocks.emplace_back(String_Convert<String>(parameterTypeName), index);

                if (parameterTypeLayout->getKind() == TypeReflection::Kind::Struct)
                {
                    Uint32 fieldCount = parameterTypeLayout->getFieldCount();
                    for (Uint32 fieldIndex = 0; fieldIndex < fieldCount; ++fieldIndex)
                    {
                        VariableLayoutReflection* fieldVariableLayout = parameterTypeLayout->getFieldByIndex(fieldIndex);
                        TypeLayoutReflection* fieldTypeLayout = fieldVariableLayout->getTypeLayout();
                        TypeReflection* fieldType = fieldVariableLayout->getType();

                        const char* fieldTypeName = fieldType->getName();
                        const char* fieldVariableName = fieldVariableLayout->getName();

                        gapi::ShaderParameterReflection::Type type = gapi::ShaderParameterReflection::Type::Unknown;

                        switch (fieldType->getKind())
                        {
                        case TypeReflection::Kind::Struct:
                        {
                            if (fieldTypeName == AnsiString("DescriptorHandle"))
                            {
                                // Maybe it is impossible to get generic type in DescriptorHandle. It always emits uint2 type.
                                // So just return combined texture sampler type.
                                type = gapi::ShaderParameterReflection::Type::BindlessHandler;
                            }
                            else
                            {
                                CUBE_LOG(Warning, Slang, "Unsupported field struct type. Only DescriptorHandle is supported.");
                            }
                            break;
                        }
                        case TypeReflection::Kind::Matrix:
                        {
                            Uint32 numRow = fieldTypeLayout->getRowCount();
                            Uint32 numCol = fieldTypeLayout->getColumnCount();
                            if (numRow == 4 && numCol == 4)
                            {
                                type = gapi::ShaderParameterReflection::Type::Matrix;
                            }
                            else
                            {
                                CUBE_LOG(Warning, Slang, "Unsupported dimension in matrix. Only 4x4 is allowed. Ignore it. ({0}x{1})", numRow, numCol);
                            }
                            break;
                        }
                        case TypeReflection::Kind::Vector:
                        {
                            TypeReflection* vectorType = fieldType->getElementType();
                            TypeReflection::ScalarType vectorScalarType = vectorType->getScalarType();
                            Uint32 numElements = fieldType->getElementCount();
                            if (vectorScalarType == TypeReflection::Int32)
                            {
                                switch (numElements)
                                {
                                case 1:
                                    type = gapi::ShaderParameterReflection::Type::Int;
                                    break;
                                case 2:
                                    type = gapi::ShaderParameterReflection::Type::Int2;
                                    break;
                                case 3:
                                    type = gapi::ShaderParameterReflection::Type::Int3;
                                    break;
                                case 4:
                                    type = gapi::ShaderParameterReflection::Type::Int4;
                                    break;
                                default:
                                    NO_ENTRY_FORMAT("Invalid vector count: {0}", numElements);
                                    break;
                                }
                            }
                            else if (vectorScalarType == TypeReflection::UInt32)
                            {
                                switch (numElements)
                                {
                                case 1:
                                    type = gapi::ShaderParameterReflection::Type::Uint;
                                    break;
                                case 2:
                                    type = gapi::ShaderParameterReflection::Type::Uint2;
                                    break;
                                case 3:
                                    type = gapi::ShaderParameterReflection::Type::Uint3;
                                    break;
                                case 4:
                                    type = gapi::ShaderParameterReflection::Type::Uint4;
                                    break;
                                default:
                                    NO_ENTRY_FORMAT("Invalid vector count: {0}", numElements);
                                    break;
                                }
                            }
                            else if (vectorScalarType == TypeReflection::Float32)
                            {
                                switch (numElements)
                                {
                                case 1:
                                    type = gapi::ShaderParameterReflection::Type::Float;
                                    break;
                                case 2:
                                    type = gapi::ShaderParameterReflection::Type::Float2;
                                    break;
                                case 3:
                                    type = gapi::ShaderParameterReflection::Type::Float3;
                                    break;
                                case 4:
                                    type = gapi::ShaderParameterReflection::Type::Float4;
                                    break;
                                default:
                                    NO_ENTRY_FORMAT("Invalid vector count: {0}", numElements);
                                    break;
                                }
                            }
                            else
                            {
                                CUBE_LOG(Warning, Slang, "Unsupported type in vector. Only int32, uint32 and float32 are allowed.");
                            }
                            break;
                        }
                        case TypeReflection::Kind::Scalar:
                        {
                            TypeReflection::ScalarType scalarType = fieldTypeLayout->getScalarType();
                            switch (scalarType)
                            {
                            case TypeReflection::ScalarType::Bool:
                                type = gapi::ShaderParameterReflection::Type::Bool;
                                break;
                            case TypeReflection::ScalarType::Int32:
                                type = gapi::ShaderParameterReflection::Type::Int;
                                break;
                            case TypeReflection::ScalarType::UInt32:
                                type = gapi::ShaderParameterReflection::Type::Uint;
                                break;
                            case TypeReflection::ScalarType::Float32:
                                type = gapi::ShaderParameterReflection::Type::Float;
                                break;
                            default:
                                CUBE_LOG(Warning, Slang, "Unsupported type in scalar.");
                                break;
                            }
                            break;
                        }
                        case TypeReflection::Kind::Resource:
                        case TypeReflection::Kind::SamplerState:
                        {
                            // Update: Slang now supports DescriptorHandle on Metal.
                            // But keep the logic even though it is no longer necessary.
                            // ---
                            // Raw resource types used for bindless access (Metal path).
                            // In this case, Bindless<T> resolves to T directly.
                            if (fieldType->getKind() == TypeReflection::Kind::SamplerState)
                            {
                                type = gapi::ShaderParameterReflection::Type::Sampler;
                                break;
                            }
                            SlangResourceShape shape = fieldType->getResourceShape();
                            if (shape & SLANG_TEXTURE_COMBINED_FLAG)
                            {
                                type = gapi::ShaderParameterReflection::Type::CombinedTextureSampler;
                                break;
                            }
                            SlangResourceShapeIntegral baseShape = shape & SLANG_RESOURCE_BASE_SHAPE_MASK;
                            if (SLANG_TEXTURE_BUFFER <= baseShape && baseShape <= SLANG_BYTE_ADDRESS_BUFFER)
                            {
                                type = gapi::ShaderParameterReflection::Type::Buffer;
                                break;
                            }
                            if (baseShape >= SLANG_TEXTURE_1D && baseShape <= SLANG_TEXTURE_CUBE)
                            {
                                type = gapi::ShaderParameterReflection::Type::Texture;
                                break;
                            }
                            if (baseShape == SLANG_ACCELERATION_STRUCTURE)
                            {
                                type = gapi::ShaderParameterReflection::Type::AccelerationStructure;
                                break;
                            }
                            CUBE_LOG(Warning, Slang, "Unsupported resource type.");
                            break;
                        }
                        default:
                            break;
                        }

                        if (type != gapi::ShaderParameterReflection::Type::Unknown)
                        {
                            Uint32 offset = fieldVariableLayout->getOffset();
                            Uint32 size = fieldTypeLayout->getSize();
                            outBlockReflection.params.emplace_back(String_Convert<String>(fieldVariableName), type, offset, size);
                        }
                        else
                        {
                            CUBE_LOG(Warning, Slang, "Unsupported field type. Ignore it. (name: {0} / type: {1})", fieldVariableName, fieldTypeName);
                        }
                    }
                }
                else
                {
                    CUBE_LOG(Warning, Slang, "Only structure is allowed in ParameterBlock. Ignore it. (name: {0})", parameterTypeLayout->getName());
                }
            }
        };

        // Parameter blocks in global scope. (used in VS/PS)
        const Uint32 numParameterBlocks = layout->getParameterCount();
        for (Uint32 blockIndex = 0; blockIndex < numParameterBlocks; ++blockIndex)
        {
            VariableLayoutReflection* blockVariableLayout = layout->getParameterByIndex(blockIndex);
            ProcessParameterBlock(blockVariableLayout, 0);
        }

        // Parameter blocks in entry point parameters. (used in CS)
        VariableLayoutReflection* entryPointVarLayout = entryPoint->getVarLayout();
        Uint32 entryPointBindOffset = entryPointVarLayout->getBindingIndex();

        const Uint32 numParameterBlocksInEntryPoint = entryPoint->getParameterCount();
        for (Uint32 blockIndex = 0; blockIndex < numParameterBlocksInEntryPoint; ++blockIndex)
        {
            VariableLayoutReflection* blockVariableLayout = entryPoint->getParameterByIndex(blockIndex);
            ProcessParameterBlock(blockVariableLayout, entryPointBindOffset);
        }
    }

    // Interface class
    void SlangHelper::Initialize()
    {
        SlangHelperPrivate::Initialize();
    }

    void SlangHelper::Shutdown()
    {
        SlangHelperPrivate::Shutdown();
    }

    Blob SlangHelper::Compile(const gapi::ShaderCreateInfo& info, const SlangCompileOptions& options, gapi::ShaderCompileResult& compileResult, gapi::ShaderReflection* pReflection)
    {
        return SlangHelperPrivate::Compile(info, options, compileResult, pReflection);
    }
} // namespace cube
