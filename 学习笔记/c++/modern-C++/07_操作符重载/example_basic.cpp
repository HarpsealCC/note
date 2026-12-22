// 操作符重载基础：成员 vs 非成员、对称运算符、前置/后置 ++、explicit operator bool
#include <iostream>
#include <ostream>

class Vec2 {
    double x_ = 0.0;
    double y_ = 0.0;

public:
    // 非 explicit：允许 double -> Vec2 隐式转换，演示对称运算符
    Vec2(double x = 0.0, double y = 0.0) : x_(x), y_(y) {}

    double x() const { return x_; }
    double y() const { return y_; }

    // 复合赋值：成员函数，返回 *this 的引用
    Vec2& operator+=(const Vec2& rhs) {
        x_ += rhs.x_;
        y_ += rhs.y_;
        return *this;
    }
    Vec2& operator-=(const Vec2& rhs) {
        x_ -= rhs.x_;
        y_ -= rhs.y_;
        return *this;
    }

    // 前置 ++：返回引用
    Vec2& operator++() {
        ++x_;
        ++y_;
        return *this;
    }
    // 后置 ++：返回旧值，int 是哑参数用于区分重载
    Vec2 operator++(int) {
        Vec2 old(*this);
        ++(*this);
        return old;
    }

    // 显式布尔转换：用于 if (v) 等语境，不参与隐式算术转换
    explicit operator bool() const { return x_ != 0.0 || y_ != 0.0; }

    // 对称二元运算符：非成员 friend，左右操作数都能隐式转换
    friend Vec2 operator+(Vec2 lhs, const Vec2& rhs) {
        lhs += rhs;
        return lhs;
    }
    friend Vec2 operator-(Vec2 lhs, const Vec2& rhs) {
        lhs -= rhs;
        return lhs;
    }
    friend Vec2 operator-(Vec2 v) {  // 一元负号（成员/非成员均可）
        return Vec2(-v.x_, -v.y_);
    }

    friend bool operator==(const Vec2& a, const Vec2& b) {
        return a.x_ == b.x_ && a.y_ == b.y_;
    }
    friend bool operator!=(const Vec2& a, const Vec2& b) {
        return !(a == b);
    }

    // 流输出：必须是非成员（ostream 在左边），通常 friend
    friend std::ostream& operator<<(std::ostream& os, const Vec2& v) {
        return os << '(' << v.x_ << ", " << v.y_ << ')';
    }
};

int main() {
    std::cout << "===== 1. 基本运算与流输出 =====\n";
    Vec2 a(1.0, 2.0);
    Vec2 b(3.0, 4.0);
    Vec2 c = a + b;
    std::cout << "  a = " << a << ", b = " << b << ", a + b = " << c << '\n';
    std::cout << "  a - b = " << (a - b) << ", -a = " << (-a) << '\n';

    std::cout << "\n===== 2. 非成员运算符的对称隐式转换 =====\n";
    std::cout << "  1.0 + a = " << (1.0 + a) << "  (1.0 -> Vec2(1,0))\n";
    std::cout << "  a + 1.0 = " << (a + 1.0) << '\n';

    std::cout << "\n===== 3. 复合赋值返回引用 =====\n";
    Vec2 d(1.0, 1.0);
    Vec2 e(2.0, 3.0);
    d += e += Vec2(1.0, 1.0);  // 右结合，依赖 += 返回引用
    std::cout << "  d = " << d << ", e = " << e << '\n';

    std::cout << "\n===== 4. 前置/后置 ++ =====\n";
    Vec2 v(0.0, 0.0);
    Vec2 pre = ++v;
    std::cout << "  after ++v: v = " << v << ", pre = " << pre << '\n';
    Vec2 post = v++;
    std::cout << "  after v++: v = " << v << ", post = " << post << '\n';

    std::cout << "\n===== 5. 比较与 explicit operator bool =====\n";
    std::cout << "  a == b? " << (a == b) << ", a != b? " << (a != b) << '\n';
    Vec2 zero;
    std::cout << "  if (a) -> " << (a ? "true" : "false")
              << ", if (zero) -> " << (zero ? "true" : "false") << '\n';
    // bool b = a;  // 编译错误：operator bool 是 explicit，防止隐式转换
    if (a) {
        std::cout << "  a is non-zero vector\n";
    }

    return 0;
}
