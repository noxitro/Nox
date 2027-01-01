//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	scene_manager.cpp
///	@brief	scene_manager
#include	"pch.h"
#include	"scene_manager.h"

#include	"node_descriptor.h"
#include	"scene_view.h"

nox::uint32 nox::ResolveExitAfterFrames(const std::span<const nox::char16* const> command_line_args)noexcept
{
	static constexpr std::u16string_view kExitAfterFramesKey = u"--exit-after-frames";

	const std::optional<std::u16string_view> value =
		nox::os::TryGetCommandLineArgValue(command_line_args, kExitAfterFramesKey);
	if ((value.has_value() == false) || (value->empty() == true))
	{
		//	指定が無い、または "--exit-after-frames" / "--exit-after-frames=" だけ。自動では終了しない。
		return 0u;
	}

	//	10進の非負整数だけを受ける。ヒープも例外も使わないので自前で読む。
	nox::uint32 parsed = 0u;
	for (const nox::char16 character : *value)
	{
		if ((character < u'0') || (character > u'9'))
		{
			//	数字でない文字が混ざっていたら指定そのものを無視する。
			//	打ち間違いで即座に終了するより、終了しない方が CI の制限時間で気付ける。
			return 0u;
		}
		parsed = (parsed * 10u) + static_cast<nox::uint32>(character - u'0');
		if (parsed > nox::kMaxExitAfterFrames)
		{
			//	方針ではなく桁あふれ対策。ここで打ち切らないとuint32を回り込む。
			return nox::kMaxExitAfterFrames;
		}
	}
	return parsed;
}

nox::services::SceneManager::SceneManager()noexcept:
	main_scene_view_(nullptr),
	exit_after_frames_(nox::ResolveExitAfterFrames(nox::os::GetCommandLineArgList())),
	frame_count_(0u),
	close_requested_(false)
{

}

nox::services::SceneManager::~SceneManager()
{

}

void	nox::services::SceneManager::Init()
{

	//	windowを生成
	{
		nox::WindowSetupDesc desc;
		desc.width = 1280;
		desc.height = 720;
		desc.window_style = nox::WindowStyle::Normal;
		desc.title_ptr = u"runtime";

		main_scene_view_ = new nox::SceneView();
		main_scene_view_->MakeWindow(desc);

		//	studio modeならウィンドウを表示しない
		if (nox::os::ContainsCommandLineArgKey(u"--studio") == false)
		{
			main_scene_view_->GetWindow().Show();
		}
	}
}

void	nox::services::SceneManager::Update()
{
	//	--exit-after-frames=N (CI のスモーク実行用)。N フレーム目にメインウィンドウを閉じる。
	//	ユーザーがウィンドウを閉じたときと同じ経路 (WM_CLOSE → WM_DESTROY → WM_QUIT) で終わるので、
	//	Terminate フェーズから reflection / memory の終了処理まで、普段の終了と同じ順に通る。
	if ((exit_after_frames_ != 0u) && (close_requested_ == false) && (++frame_count_ >= exit_after_frames_))
	{
		if (main_scene_view_ != nullptr)
		{
			main_scene_view_->GetWindow().RequestClose();
		}
		close_requested_ = true;
	}
}

void	nox::services::SceneManager::Terminate()
{
	nox::util::SafeDelete(main_scene_view_);
}

const nox::NodeDescriptor& nox::services::SceneManager::GetNodeDescriptor()noexcept
{
	return node_descriptor_v<
		Register<kPhaseInit>,
		Register<kPhaseUpdate>,
		Register<kPhaseTerminate>
	>;
}
