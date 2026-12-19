#include "VanaheimPCH.h"
#include "Mesh_Base.h"
#include <cstddef>

#include "Graphics.h"
#include "OBJParser.h"
#include "Scene.h"
#include "Material.h"

Mesh_Base::Mesh_Base()
		  : Mesh_Base("")
{}
Mesh_Base::Mesh_Base(const std::string& path)
		  : m_IsInitialized(false)
		  , m_IsRendered(false)
		  , m_FilePath(path)
		  , m_AmountIndices()
		  , m_AmountVertices()
		  , m_AmountInstances()
		  , m_pIBuffer(nullptr)
		  , m_pVBuffer(nullptr)
		  , m_pInstanceBuffer(nullptr)
		  , m_pInputLayout(nullptr)
		  , m_InstancePositionData(std::vector<DirectX::XMFLOAT3>())
{}
Mesh_Base::~Mesh_Base()
{
	DELETE_RESOURCE(m_pIBuffer);
	DELETE_RESOURCE(m_pVBuffer);
	DELETE_RESOURCE(m_pInstanceBuffer);
	DELETE_RESOURCE(m_pInputLayout);
}

bool Mesh_Base::SurfaceHit(const DirectX::XMMATRIX& world,const DirectX::XMVECTOR& start,
    const DirectX::XMVECTOR& ray,bool vertex,DirectX::XMFLOAT3& result) const
{
    using namespace DirectX;
    if(m_points.empty() || m_triangles.empty() || std::abs(XMVectorGetX(XMMatrixDeterminant(world)))<1.e-8f)return false;
    const auto inv=XMMatrixInverse(nullptr,world);
    const auto origin=XMVector3TransformCoord(start,inv);
    const auto dir=XMVector3Normalize(XMVector3TransformNormal(ray,inv));
    float nearest=FLT_MAX;
    size_t index=0;
    for(size_t i=0;i+2<m_triangles.size();i+=3){
        auto a=m_triangles[i],b=m_triangles[i+1],c=m_triangles[i+2];
        if(a>=m_points.size() || b>=m_points.size() || c>=m_points.size())continue;
        float distance=0;
        if(TriangleTests::Intersects(origin,dir,XMLoadFloat3(&m_points[a]),XMLoadFloat3(&m_points[b]),XMLoadFloat3(&m_points[c]),distance)
            && distance<nearest){nearest=distance;index=i;}
    }
    if(nearest==FLT_MAX)return false;
    auto hit=XMVector3TransformCoord(XMVectorAdd(origin,XMVectorScale(dir,nearest)),world);
    if(vertex){
        float best=FLT_MAX;
        auto point=hit;
        for(size_t j=0;j<3;j++){
            auto v=XMVector3TransformCoord(XMLoadFloat3(&m_points[m_triangles[index+j]]),world);
            float d=XMVectorGetX(XMVector3LengthSq(XMVectorSubtract(v,point)));
            if(d<best){hit=v;best=d;}
        }
    }
    XMStoreFloat3(&result,hit);
    return true;
}

void Mesh_Base::SwapGeometry(Mesh_Base& other)
{
    std::swap(m_pVBuffer,other.m_pVBuffer);
    std::swap(m_pIBuffer,other.m_pIBuffer);
    std::swap(m_AmountVertices,other.m_AmountVertices);
    std::swap(m_AmountIndices,other.m_AmountIndices);
    std::swap(m_bounds,other.m_bounds);
    terrainGrid.swap(other.terrainGrid);
    m_skin.swap(other.m_skin);
    m_points.swap(other.m_points);
    m_triangles.swap(other.m_triangles);
}

void Mesh_Base::Initialize()
{
	if (m_IsInitialized)
		return;

	std::vector<Vertex_Input> vertices{};
	std::vector<uint32_t> indices{};

	OBJParser parser{};
	parser.LoadOBJModel(m_FilePath, vertices, indices);

	DebugLogger* pLogger = Locator::GetDebugLoggerService();
	ID3D11Device* pDevice{ Locator::GetGraphicsService()->GetDevice() };
	pLogger->LogHRESULT(CreateVertexBuffer(pDevice, vertices), "Mesh::CreateVertexBuffer", __FILE__, std::to_string(__LINE__));
	pLogger->LogHRESULT(CreateIndexBuffer(pDevice, indices), "Mesh::CreateIndexBuffer", __FILE__, std::to_string(__LINE__));
}
void Mesh_Base::Initialize(const std::vector<Vertex_Input>& vertices, const std::vector<uint32_t>& indices)
{
	DebugLogger* pLogger = Locator::GetDebugLoggerService();
	ID3D11Device* pDevice{ Locator::GetGraphicsService()->GetDevice() };
	pLogger->LogHRESULT(CreateVertexBuffer(pDevice, vertices), "Mesh::CreateVertexBuffer", __FILE__, std::to_string(__LINE__));
	pLogger->LogHRESULT(CreateIndexBuffer(pDevice, indices), "Mesh::CreateIndexBuffer", __FILE__, std::to_string(__LINE__));
}
void Mesh_Base::PostInitialize(Material* pMaterial)
{
	if (m_IsInitialized)
		return;

	DebugLogger* pLogger = Locator::GetDebugLoggerService();
	ID3D11Device* pDevice{ Locator::GetGraphicsService()->GetDevice() };

	HRESULT hr{};
	hr = CreateVertex_InputLayout(pDevice, pMaterial);
	pLogger->LogHRESULT(hr, "Mesh::CreateVertex_InputLayout", __FILE__, std::to_string(__LINE__));
}

HRESULT Mesh_Base::CreateVertex_InputLayout(ID3D11Device* pDevice, Material* pMaterial)
{
	// ********************************
	// Create vertex input layout
	// ********************************
	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_input_element_desc
	static const uint32_t numElements{ 7 };
	D3D11_INPUT_ELEMENT_DESC vertexDesc[numElements]{};
	{
		/* D3D11_INPUT_ELEMENT_DESC - Parameters */
		LPCSTR                     SemanticName{ "POSITION" };
		UINT                       SemanticIndex{ 0 };
		DXGI_FORMAT                Format{ DXGI_FORMAT_R32G32B32_FLOAT };
		UINT                       InputSlot{ 0 };
		UINT                       AlignedByteOffset{ 0 };
		D3D11_INPUT_CLASSIFICATION InputSlotClass{ D3D11_INPUT_PER_VERTEX_DATA };
		UINT                       InstanceDataStepRate{ 0 };
		vertexDesc[0] = { SemanticName, SemanticIndex, Format, InputSlot, AlignedByteOffset, InputSlotClass, InstanceDataStepRate };
	}
	{
		/* D3D11_INPUT_ELEMENT_DESC - Parameters */
		LPCSTR                     SemanticName{ "COLOR" };
		UINT                       SemanticIndex{ 0 };
		DXGI_FORMAT                Format{ DXGI_FORMAT_R32G32B32_FLOAT };
		UINT                       InputSlot{ 0 };
		UINT                       AlignedByteOffset{ 12 };
		D3D11_INPUT_CLASSIFICATION InputSlotClass{ D3D11_INPUT_PER_VERTEX_DATA, };
		UINT                       InstanceDataStepRate{ 0 };
		vertexDesc[1] = { SemanticName, SemanticIndex, Format, InputSlot, AlignedByteOffset, InputSlotClass, InstanceDataStepRate };
	}
	{
		/* D3D11_INPUT_ELEMENT_DESC - Parameters */
		LPCSTR                     SemanticName{ "TEXCOORD" };
		UINT                       SemanticIndex{ 0 };
		DXGI_FORMAT                Format{ DXGI_FORMAT_R32G32_FLOAT };
		UINT                       InputSlot{ 0 };
		UINT                       AlignedByteOffset{ 24 };
		D3D11_INPUT_CLASSIFICATION InputSlotClass{ D3D11_INPUT_PER_VERTEX_DATA, };
		UINT                       InstanceDataStepRate{ 0 };
		vertexDesc[2] = { SemanticName, SemanticIndex, Format, InputSlot, AlignedByteOffset, InputSlotClass, InstanceDataStepRate };
	}
	{	// instance STUFF
		/* D3D11_INPUT_ELEMENT_DESC - Parameters */
		LPCSTR                     SemanticName{ "INSTANCEPOS" };
		UINT                       SemanticIndex{ 0 };
		DXGI_FORMAT                Format{ DXGI_FORMAT_R32G32B32_FLOAT };
		UINT                       InputSlot{ 1 };
		UINT                       AlignedByteOffset{ 0 };
		D3D11_INPUT_CLASSIFICATION InputSlotClass{ D3D11_INPUT_PER_INSTANCE_DATA, };
		UINT                       InstanceDataStepRate{ 1 };
		vertexDesc[3] = { SemanticName, SemanticIndex, Format, InputSlot, AlignedByteOffset, InputSlotClass, InstanceDataStepRate };
	}

	{	// instance STUFF
		/* D3D11_INPUT_ELEMENT_DESC - Parameters */
		LPCSTR                     SemanticName{ "INSTANCELENGTHVONE" };
		UINT                       SemanticIndex{ 0 };
		DXGI_FORMAT                Format{ DXGI_FORMAT_R32G32B32A32_FLOAT };
		UINT                       InputSlot{ 2 };
		UINT                       AlignedByteOffset{ 0 };
		D3D11_INPUT_CLASSIFICATION InputSlotClass{ D3D11_INPUT_PER_INSTANCE_DATA, };
		UINT                       InstanceDataStepRate{ 1 };
		vertexDesc[4] = { SemanticName, SemanticIndex, Format, InputSlot, AlignedByteOffset, InputSlotClass, InstanceDataStepRate };
	}
	{	// instance STUFF
		/* D3D11_INPUT_ELEMENT_DESC - Parameters */
		LPCSTR                     SemanticName{ "INSTANCELENGTHVTWO" };
		UINT                       SemanticIndex{ 0 };
		DXGI_FORMAT                Format{ DXGI_FORMAT_R32G32B32A32_FLOAT };
		UINT                       InputSlot{ 3 };
		UINT                       AlignedByteOffset{ 0 };
		D3D11_INPUT_CLASSIFICATION InputSlotClass{ D3D11_INPUT_PER_INSTANCE_DATA, };
		UINT                       InstanceDataStepRate{ 1 };
		vertexDesc[5] = { SemanticName, SemanticIndex, Format, InputSlot, AlignedByteOffset, InputSlotClass, InstanceDataStepRate };
	}


	// ********************************
	// Create Input Layout
	// ********************************
	vertexDesc[6] = { "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(Vertex_Input, Normal)), D3D11_INPUT_PER_VERTEX_DATA, 0 };
	D3DX11_PASS_DESC passDesc{};
	HRESULT hr{ pMaterial->GetTechnique()->GetPassByIndex(0)->GetDesc(&passDesc) };
	if (FAILED(hr))
	{
		LOG_HRESULT(hr, "Mesh::CreateVertex_InputLayout", __FILE__, std::to_string(__LINE__));
		return hr;
	}

	/* CreateInputLayout - Parameters */
	const D3D11_INPUT_ELEMENT_DESC* pInputElementDescs{ vertexDesc };
	UINT nbrElements{ numElements };
	const void* pShaderBytecodeWithInputSignature{ passDesc.pIAInputSignature };
	size_t bytecodeLength{ passDesc.IAInputSignatureSize };
	ID3D11InputLayout** ppInputLayout{ &m_pInputLayout };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createinputlayout
	return pDevice->CreateInputLayout(pInputElementDescs, nbrElements, pShaderBytecodeWithInputSignature, bytecodeLength, ppInputLayout);
}
HRESULT Mesh_Base::CreateIndexBuffer(ID3D11Device* pDevice, const std::vector<uint32_t>& iBuffer)
{
	if (!pDevice || iBuffer.empty() || iBuffer.size() > (0xffffffffu / sizeof(uint32_t)))
		return E_INVALIDARG;

	if (m_pIBuffer)
	{
		DELETE_RESOURCE(m_pIBuffer);
	}

	// ********************************
	// Create Index Buffer
	// ********************************
	m_AmountIndices = (uint32_t)iBuffer.size();
    if(iBuffer.size()<=750000)m_triangles=iBuffer;
    else m_triangles.clear();
	D3D11_BUFFER_DESC ibd{};
	ZeroMemory(&ibd, sizeof(ibd));
	ibd.Usage = D3D11_USAGE_IMMUTABLE;
	ibd.ByteWidth = static_cast<UINT>(sizeof(uint32_t) * m_AmountIndices);
	ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
	ibd.CPUAccessFlags = 0;
	ibd.MiscFlags = 0;

	D3D11_SUBRESOURCE_DATA initData_IBuffer{};
	ZeroMemory(&initData_IBuffer, sizeof(initData_IBuffer));
	initData_IBuffer.pSysMem = iBuffer.data();

	/* CreateBuffer - Parameters */
	const D3D11_BUFFER_DESC* pIBufferDesc{ &ibd };
	const D3D11_SUBRESOURCE_DATA* pInitialData_IBuffer{ &initData_IBuffer };
	ID3D11Buffer** ppIBuffer{ &m_pIBuffer };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createbuffer
	return pDevice->CreateBuffer(pIBufferDesc, pInitialData_IBuffer, ppIBuffer);
}
HRESULT Mesh_Base::CreateVertexBuffer(ID3D11Device* pDevice, const std::vector<Vertex_Input>& vBuffer)
{
	if (!pDevice || vBuffer.empty() || vBuffer.size() > (0xffffffffu / sizeof(Vertex_Input)))
		return E_INVALIDARG;

	if (m_pVBuffer)
	{
		DELETE_RESOURCE(m_pVBuffer);
	}

	// ********************************
	// Create vertex buffer
	// ********************************
	DirectX::BoundingBox::CreateFromPoints(m_bounds,vBuffer.size(),&vBuffer.front().Position,sizeof(Vertex_Input));
    m_AmountVertices = (uint32_t)vBuffer.size();
    m_points.clear();
    if(vBuffer.size()<=250000){
        m_points.reserve(vBuffer.size());
        for(const auto& vertex:vBuffer)m_points.push_back(vertex.Position);
    }
	D3D11_BUFFER_DESC vbd{};
	ZeroMemory(&vbd, sizeof(vbd));
	vbd.Usage = m_skin ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_IMMUTABLE;
	vbd.ByteWidth = static_cast<UINT>(sizeof(Vertex_Input) * m_AmountVertices);
	vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vbd.CPUAccessFlags = m_skin ? static_cast<UINT>(D3D11_CPU_ACCESS_WRITE) : 0u;
	vbd.MiscFlags = 0;

	D3D11_SUBRESOURCE_DATA initData_VBuffer{};
	ZeroMemory(&initData_VBuffer, sizeof(initData_VBuffer));
	initData_VBuffer.pSysMem = vBuffer.data();

	/* CreateBuffer - Parameters */
	const D3D11_BUFFER_DESC* pVBufferDesc{ &vbd };
	const D3D11_SUBRESOURCE_DATA* pInitialData_VBuffer{ &initData_VBuffer };
	ID3D11Buffer** ppVBuffer{ &m_pVBuffer };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createbuffer
	return pDevice->CreateBuffer(pVBufferDesc, pInitialData_VBuffer, ppVBuffer);
}

void Mesh_Base::AttachSkin(std::shared_ptr<const Skeletal::Rig> rig,const std::vector<Vertex_Input>& vertices,
                           Skeletal::Playback playback)
{
    Skeletal::Check(!m_pVBuffer && rig && rig->influences.size()==vertices.size() &&
        Skeletal::Valid(*rig,playback),"Invalid skin or playback settings");
    auto state=std::make_unique<SkinState>();
    state->rig=std::move(rig);
    state->bind=vertices;
    state->posed=vertices;
    state->time=playback.start;
    state->playback=playback;
    Skeletal::Check(state->palette.Evaluate(*state->rig,playback.clip,state->time),"Invalid initial pose");
    m_skin=std::move(state);
}

void Mesh_Base::SetPlayback(Skeletal::Playback playback)
{
    if(!m_skin || !Skeletal::Valid(*m_skin->rig,playback))return;
    m_skin->playback=playback;
    m_skin->controller={};
    m_skin->requested=false;
    m_skin->time=playback.start;
    m_skin->dirty=true;
}

void Mesh_Base::AdvanceSkin(float dt)
{
    if(!m_skin || m_skin->rig->clips.empty())return;
    auto& state=*m_skin;
    const auto& clip=state.rig->clips[state.playback.clip];
    const float next=Skeletal::Advance(state.time,dt,clip,state.playback);
    if(state.controller.Tick(*state.rig,state.playback,dt,state.requested))state.dirty=true;
    if(next!=state.time){state.time=next;state.dirty=true;}
}

// Upload at most once per rendered pose, before both cascades and all color views.
bool Mesh_Base::UploadPose(ID3D11DeviceContext* context)
{
    if(!m_skin || !m_skin->dirty)return true;
    auto& state=*m_skin;
    if(!context || !m_pVBuffer || state.bind.size()!=m_AmountVertices ||
        !state.palette.Evaluate(*state.rig,state.playback.clip,state.time,state.playback.response,
            state.controller.time,state.controller.Weight()))return false;
    for(size_t i=0;i<state.bind.size();++i){
        const auto& p=state.bind[i].Position;
        const auto& n=state.bind[i].Normal;
        Skeletal::Vec position,normal;
        state.palette.Deform(state.rig->influences[i],{p.x,p.y,-p.z,1},{n.x,n.y,-n.z,0},position,normal);
        if(!Skeletal::Finite(position) || !Skeletal::Finite(normal))return false;
        state.posed[i].Position={position[0],position[1],-position[2]};
        state.posed[i].Normal={normal[0],normal[1],-normal[2]};
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if(FAILED(context->Map(m_pVBuffer,0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return false;
    std::memcpy(mapped.pData,state.posed.data(),state.posed.size()*sizeof(Vertex_Input));
    context->Unmap(m_pVBuffer,0);
    DirectX::BoundingBox::CreateFromPoints(m_bounds,state.posed.size(),&state.posed.front().Position,sizeof(Vertex_Input));
    for(size_t i=0;i<m_points.size();++i)m_points[i]=state.posed[i].Position;
    state.dirty=false;
    return true;
}
