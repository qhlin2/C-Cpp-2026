#include <iostream>
#include <stdexcept>
#include <string>

/* 安全数组：支持下标越界检查、operator[]，并用模板支持任意类型 */
template <typename T>
class SafeArray {
private:
    T *data;
    int n;

public:
    explicit SafeArray(int size = 0) : data(nullptr), n(0) {
        if (size < 0) {
            throw std::invalid_argument("SafeArray: negative size");
        }
        n = size;
        data = (n > 0) ? new T[n]() : nullptr;
    }

    SafeArray(const SafeArray &other) : data(nullptr), n(0) {
        n = other.n;
        data = (n > 0) ? new T[n] : nullptr;
        for (int i = 0; i < n; i++) {
            data[i] = other.data[i];
        }
    }

    SafeArray &operator=(const SafeArray &other) {
        if (this == &other) return *this;
        T *new_data = (other.n > 0) ? new T[other.n] : nullptr;
        if (new_data != nullptr) {
            for (int i = 0; i < other.n; i++) new_data[i] = other.data[i];
        }
        delete[] data;
        data = new_data;
        n = other.n;
        return *this;
    }

    ~SafeArray() {
        delete[] data;
    }

    int size() const {
        return n;
    }

    /* 下标运算：越界时抛出异常，而不是访问非法内存 */
    T &operator[](int index) {
        if (index < 0 || index >= n) {
            throw std::out_of_range("SafeArray: index out of range");
        }
        return data[index];
    }

    const T &operator[](int index) const {
        if (index < 0 || index >= n) {
            throw std::out_of_range("SafeArray: index out of range");
        }
        return data[index];
    }
};

int main() {
    try {
        SafeArray<int> a(5);
        for (int i = 0; i < a.size(); ++i) {
            a[i] = (i + 1) * 10;
        }

        std::cout << "int array: ";
        for (int i = 0; i < a.size(); ++i) {
            std::cout << a[i] << ' ';
        }
        std::cout << "\na[2] = " << a[2] << '\n';

        /* 模板也能保存其他类型 */
        SafeArray<double> d(3);
        for (int i = 0; i < d.size(); ++i) d[i] = i + 0.5;
        std::cout << "double array: ";
        for (int i = 0; i < d.size(); ++i) std::cout << d[i] << ' ';
        std::cout << '\n';

        /* 下面这行会触发越界检查 */
        try {
            int bad = a[5];
            std::cout << "a[5] = " << bad << '\n';
        } catch (const std::out_of_range &e) {
            std::cout << "Error: " << e.what() << '\n';
        }
    } catch (const std::exception &e) {
        std::cerr << "Error: " << e.what() << '\n';
    }

    return 0;
}
