//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	scene_manager.h
///	@brief	scene_manager
#pragma once
#include	"service.h"
#include	"ecs_definitions.h"

namespace nox
{
	class SceneView;

	/// @brief --exit-after-frames で受け付ける最大のフレーム数
	inline constexpr nox::uint32 kMaxExitAfterFrames = 100'000'000u;

	/// @brief 起動引数から、自動で終了するまでのフレーム数を決める
	/// @param command_line_args コマンドライン引数の列
	/// @return 終了するまでのフレーム数。0 なら自動では終了しない
	[[nodiscard]] nox::uint32 ResolveExitAfterFrames(std::span<const nox::char16* const> command_line_args)noexcept;
}

namespace nox::services
{
	class SceneManager final : public nox::Service<SceneManager>
	{
		NOX_ECS_DECLARE_VERIFY(SceneManager);
	public:
		SceneManager()noexcept;
		~SceneManager();

		inline nox::SceneView& GetMainSceneView() noexcept { return *main_scene_view_; }
		inline const nox::SceneView& GetMainSceneView()const noexcept { return *main_scene_view_; }

	private:
		void	Init();
		void	Update();
		void	Terminate();
	public:
		static constexpr PhaseInit kPhaseInit{ &SceneManager::Init };
		static constexpr PhaseUpdate kPhaseUpdate{ &SceneManager::Update };
		static constexpr PhaseTerminate kPhaseTerminate{ &SceneManager::Terminate };

		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept;

	private:
		nox::SceneView* main_scene_view_;

		nox::Vector<std::reference_wrapper<nox::SceneView>> scene_view_list_;

		/// @brief --exit-after-frames の値。0 なら自動では終了しない
		const nox::uint32 exit_after_frames_;

		/// @brief Updateを呼ばれた回数
		nox::uint32 frame_count_;

		/// @brief --exit-after-frames による終了要求を出し終えたか。要求は 1 回だけ出す。
		bool close_requested_;
	};
}