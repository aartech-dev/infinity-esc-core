#pragma once
/**
 * @file temperature.hpp
 * @brief Board temperature sensor abstraction.
 */

namespace infinity::esc::sensors {

  /**
   * @interface IBoardTemperature
   * @brief Abstract temperature interface for board/MCU/FET temperature sensing.
   */
  class IBoardTemperature {
  public:
    virtual ~IBoardTemperature() = default;

    /** Initialize the temperature sensor; return true on success. */
    virtual bool init() = 0;

    /** Read temperature in Celsius. Returns true on success. */
    virtual bool read(float& t_c) = 0;
  };

  /**
   * @class BoardTempStub
   * @brief No-op temperature sensor (returns nominal value; read() may return false).
   */
  class BoardTempStub final : public IBoardTemperature {
  public:
    bool init() override { return true; }
    bool read(float& t_c) override { t_c = 30.0f; return false; }
  };

} // namespace infinity::esc::sensors
