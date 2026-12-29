//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	updater_graph.h
///	@brief	updater_graph
#pragma once
#include	"updater_node.h"

namespace nox
{
	struct NodeDescriptor;
	class ServiceContainer;
	class World;

	/// @brief		実行
	/// @details	Add()で集めた記述子から、Build()で段階ごとの実行順を1度だけ組む。毎フレームは、組んだ配列を順に呼ぶだけ
	class UpdaterGraph final
	{
	public:
		enum class Stage : nox::uint8
		{
			Init,
			Update,
			Terminate,
			_Max
		};

		/// @brief ノードの記述子を足す。Build()より前に呼ぶこと
		void Add(std::span<const nox::NodeDescriptor* const> node_descriptors);

		/// @brief		実行順を組み、各ノードへ渡す引数を引いておく
		/// @details	順番は登録順に左右されない。
		///				- Init		: 引数に受け取るServiceを先に初期化する。決まらない所は型名の順
		///				- Update	: 型名の順、同じ型の中はメソッド名の順
		///				- Terminate	: Initの逆順
		/// @return Initの引数が循環していて順番を決められなければfalse
		[[nodiscard]] bool Build(nox::World& world, const nox::ServiceContainer& service_container);

		/// @brief 指定した段階のノードを順に実行する
		void Execute(Stage stage)const;

	private:
		struct Node final
		{
			void(*invoke)(void* owner, void* const* args, nox::detail::updater_graph::NodeFrameContext& frame);
			void* owner;
			void* const* args;
		};

		/// @brief 記述子を、Serviceを初期化する順に並べ替える
		[[nodiscard]] bool SortByInitOrder(const nox::ServiceContainer& service_container);
		void AddNodes(Stage stage, nox::detail::updater_graph::NodeTrigger trigger, const nox::NodeDescriptor& node_descriptor, nox::World& world, const nox::ServiceContainer& service_container);

	private:
		nox::Vector<const nox::NodeDescriptor*> node_descriptors_;

		/// @brief 段階ごとの、実行する順のノード
		std::array<nox::Vector<Node>, static_cast<std::size_t>(Stage::_Max)> nodes_;

		/// @brief 全ノードの引数の実体。Node::argsはこの中を指す
		nox::Vector<void*> args_;
	};
}