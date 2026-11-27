#pragma once

#include "crow_all.h"
#include "utils.h"
#include <chrono>

namespace dj {

class Client {
  public:
    Client(crow::websocket::connection *conn);

    void Close(const std::string &reason);

    crow::websocket::connection &conn() const;

  private:
    crow::websocket::connection *conn_;
};
} // namespace dj
