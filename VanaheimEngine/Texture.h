#pragma once
#include "Observer.h"
#include <string>
#include <memory>

class Texture final : public Observer
{
	public:
		Texture(const std::string& filePath);
		enum class ColorSpace { AssetDefault, SRGB, Linear };
		Texture(const std::string& filePath, const bool isEditorResource, ColorSpace colorSpace = ColorSpace::AssetDefault);
		~Texture();

		Texture(const Texture&) = delete;
		Texture& operator=(const Texture&) = delete;
		Texture(Texture&&) = delete;
		Texture& operator=(Texture&&) = delete;

		void Initialize(const std::string& filePath);
        static std::shared_ptr<Texture> Acquire(const std::string& path,ColorSpace space);
        static HRESULT BakeDDS(const std::wstring& input,const std::wstring& output);

		virtual void onNotify(ObserverEvent event) override;

		ID3D11ShaderResourceView* GetShaderResourceView() const { return m_pShaderResourceView; };
		const std::string& GetFilePath() const { return m_Path; }

		bool GetIsEditorResource() const { return m_EditorResource; }

	private:
		friend class SceneSerializer;

		bool m_EditorResource;
		ColorSpace m_colorSpace;
		std::string m_Path;
		ID3D11ShaderResourceView* m_pShaderResourceView;

		void LoadImageFromFile(DirectX::ScratchImage* pImage, DirectX::TexMetadata& info, const std::string& filePath);
};