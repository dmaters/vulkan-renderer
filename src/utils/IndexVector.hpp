#pragma once
#include <ranges>
#include <tuple>
#include <vector>

template <typename Idx, typename T>
class IndexVector : public std::vector<T> {
	using Base = std::vector<T>;

public:
	auto items() const {
		return static_cast<const Base&>(*this) | std::views::enumerate | std::views::transform([](const auto& e) {
				   const auto& [index, value] = e;
				   return std::tuple<Idx, const T&> {Idx(index), value};
			   });
	}

	T& operator[](Idx idx) { return Base::operator[](static_cast<std::size_t>(idx)); }
	const T& operator[](Idx idx) const { return Base::operator[](static_cast<std::size_t>(idx)); }
};
