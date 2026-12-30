//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	world_random_test.cpp
///	@brief	構造変更を決まった乱数で繰り返し、単純なモデルと突き合わせる検証。
#include	"pch.h"
#include	"world_test_module.h"

namespace
{
	struct A final : public nox::Component<A> { nox::uint32 value; };
	struct B final : public nox::Component<B> { std::array<nox::uint64, 3> values; };
	struct C final : public nox::Component<C> {};

	///	@brief	entity 1つの正解
	struct Model final
	{
		nox::Entity entity;
		std::optional<nox::uint32> a;
		std::optional<nox::uint64> b;
		bool c = false;

		///	@brief	次のtickのOnAddを待っているか、既に呼ばれているか
		[[nodiscard]] bool IsWatched()const noexcept { return a.has_value() && c == false; }
	};

	///	@brief	今、Queryに入っていると知らされているentityと、そのときのAの値
	std::vector<std::pair<nox::Entity, nox::uint32>> g_watched;
	nox::uint32 g_error_count = 0u;

	auto FindWatched(const nox::Entity entity) { return std::ranges::find(g_watched, entity, &std::pair<nox::Entity, nox::uint32>::first); }

	struct Watch final : public nox::EntitySystem<Watch, nox::ExcludeComponents<C>>
	{
		static void OnAdd(const nox::Entity entity, const A& a)
		{
			g_error_count += FindWatched(entity) != g_watched.end();
			g_watched.emplace_back(entity, a.value);
		}
		static void OnUpdate(const nox::Entity entity, const A& a)
		{
			//	毎tickのメソッドは、必ずAddの後に呼ばれる
			const auto it = FindWatched(entity);
			g_error_count += it == g_watched.end() || it->second != a.value;
		}
		static void OnRemove(const nox::Entity entity, const A& a)
		{
			const auto it = FindWatched(entity);
			g_error_count += it == g_watched.end() || it->second != a.value;
			if (it != g_watched.end())
			{
				g_watched.erase(it);
			}
		}
	};

	class Random final
	{
	public:
		nox::uint32 operator()(const nox::uint32 count)noexcept
		{
			state_ ^= state_ << 13u;
			state_ ^= state_ >> 17u;
			state_ ^= state_ << 5u;
			return state_ % count;
		}
	private:
		nox::uint32 state_ = 2463534242u;
	};

	///	@brief	nox::Worldかnox::EntityCommandsへ、でたらめな変更を1つ加え、同じことをモデルにもする
	template<class Target>
	void ApplyRandomChange(Target& target, std::vector<Model>& models, Random& random)
	{
		const nox::uint32 kind = random(10u);
		if (models.empty() || (kind == 0u && models.size() < 300u))
		{
			models.emplace_back().entity = target.CreateEntity();
			return;
		}

		const std::size_t index = random(static_cast<nox::uint32>(models.size()));
		Model& model = models[index];
		const nox::uint32 value = random(1000u) + 1u;
		switch (kind)
		{
		case 1u:
			target.Delete(model.entity);
			model = models.back();
			models.pop_back();
			break;
		case 2u:
		case 3u:
		{
			A a;
			a.value = value;
			target.AddComponent(model.entity, a);
			model.a = model.a.value_or(value);
			break;
		}
		case 4u:
			target.template RemoveComponent<A>(model.entity);
			model.a.reset();
			break;
		case 5u:
		{
			B b;
			b.values = { value, value, value };
			target.AddComponent(model.entity, b);
			model.b = model.b.value_or(value);
			break;
		}
		case 6u:
			target.template RemoveComponent<B>(model.entity);
			model.b.reset();
			break;
		case 7u:
			target.template AddComponent<C>(model.entity);
			model.c = true;
			break;
		case 8u:
			target.template RemoveComponent<C>(model.entity);
			model.c = false;
			break;
		default:
			target.template AddComponent<B>(model.entity);
			model.b = model.b.value_or(0u);
			break;
		}
	}

	nox::uint32 CountMismatches(const nox::World& world, const std::vector<Model>& models)
	{
		nox::uint32 count = 0u;
		for (const Model& model : models)
		{
			const A* const a = world.GetComponent<A>(model.entity);
			const B* const b = world.GetComponent<B>(model.entity);
			count += world.IsAlive(model.entity) == false;
			count += model.a.has_value() != (a != nullptr) || (a != nullptr && a->value != *model.a);
			count += model.b.has_value() != (b != nullptr) || (b != nullptr && b->values != std::array<nox::uint64, 3>{ *model.b, *model.b, *model.b });
			count += model.c != (world.GetComponent<C>(model.entity) != nullptr);
		}
		return count;
	}
}

///	@brief	その場の変更と、積んでまとめて反映する変更を混ぜても、1つずつ順に適用した結果と一致する。
TEST(WorldRandom, MatchesSimpleModel)
{
	g_watched.clear();
	g_error_count = 0u;

	nox::World world;
	world.Init<nox::test::ModuleOf<Watch>>();
	std::vector<Model> models;
	Random random;
	nox::uint32 mismatch_count = 0u;

	for (nox::int32 tick = 0; tick < 1500; ++tick)
	{
		for (nox::uint32 i = random(12u); i > 0u; --i)
		{
			ApplyRandomChange(world, models, random);
		}
		mismatch_count += CountMismatches(world, models);

		nox::EntityCommands commands = world.GetEntityCommands();
		for (nox::uint32 i = random(24u); i > 0u; --i)
		{
			ApplyRandomChange(commands, models, random);
		}
		world.Update();
		mismatch_count += CountMismatches(world, models);

		//	知らせてあるentityは、どれも今のモデルでもQueryに入っている
		for (const auto& [entity, value] : g_watched)
		{
			const auto it = std::ranges::find(models, entity, &Model::entity);
			mismatch_count += it == models.end() || it->IsWatched() == false || *it->a != value;
		}
	}

	//	変更を止めて1 tick進めると、Queryに入っているentityと一致する
	world.Update();
	EXPECT_EQ(g_watched.size(), static_cast<std::size_t>(std::ranges::count_if(models, &Model::IsWatched)));
	EXPECT_EQ(mismatch_count, 0u);
	EXPECT_EQ(g_error_count, 0u);
	EXPECT_GT(models.size(), 50u);
}
