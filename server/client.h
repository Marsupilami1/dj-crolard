#pragma once

#include "crow_all.h"
#include "utils.h"
#include <chrono>

namespace dj {

class Client {
  public:
    Client(crow::websocket::connection *conn);

    void Touch();
    bool IsExpired(const Clock::time_point &now,
                   const std::chrono::seconds &elapsed);
    void Close(const std::string &reason);

    crow::websocket::connection &conn() const;

  private:
    crow::websocket::connection *conn_;
    Clock::time_point last_seen_;
};
} // namespace dj
