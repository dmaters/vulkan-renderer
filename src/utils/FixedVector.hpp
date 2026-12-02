#pragma once

#include <array>
#include <cassert>
#include <span>

template <typename T, std::size_t N>
class FixedVector {
private:
	std::array<T, N> m_elements;
	std::size_t m_count = 0;

public:
	void push_back(T value) {
		m_elements[m_count] = value;
		m_count += 1;
	}
	std::size_t size() const { return m_count; }

	T& operator[](std::size_t i) {
		assert(i < m_count);
		return m_elements[i];
	}
	const T& operator[](std::size_t i) const {
		assert(i < m_count);
		return m_elements[i];
	}

	std::span<const T> items() const { return std::span(m_elements).subspan(0, m_count); }
};
