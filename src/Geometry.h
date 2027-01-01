#pragma once

/// A point: in millimetres on the board or its picture, or in pixels on the
/// screen, from the top left.
struct Point
{
    float x = 0.0f;
    float y = 0.0f;

    bool operator==(const Point&) const = default;
};

/// An upright rectangle, in the same units as its points.
struct Box
{
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;

    bool operator==(const Box&) const = default;

    float Width() const { return right - left; }
    float Height() const { return bottom - top; }
    Point Middle() const { return { (left + right) * 0.5f, (top + bottom) * 0.5f }; }

    /// Whether `p` is in it, or no farther than `margin` outside.
    bool Contains(Point p, float margin = 0.0f) const
    {
        return p.x >= left - margin && p.x < right + margin && p.y >= top - margin && p.y < bottom + margin;
    }

    bool Overlaps(const Box& other) const
    {
        return left < other.right && other.left < right && top < other.bottom && other.top < bottom;
    }
};
