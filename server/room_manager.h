#pragma once

#include "crow_all.h"
#include "room.h"
#include "utils.h"
#include "ytapi.h"

#include <memory>
#include <unordered_map>

namespace dj {

class RoomManager {
  public:
    RoomManager(asio::io_context *ioc, dj::YtApi &yt);

    void AddClient(const std::string &name, crow::websocket::connection *conn);
    void RemoveClient(crow::websocket::connection &conn);

    void HandleMessage(crow::websocket::connection &conn,
                       const crow::json::rvalue &req);

    crow::json::wvalue GetSummary() const;

  private:
    Room *GetRoom(crow::websocket::connection *conn);
    Room *GetRoom(const std::string &name);

    void CreateRoom(const std::string &name);

    std::unordered_map<crow::websocket::connection *, std::string> conn_rooms_;
    std::unordered_map<std::string, std::unique_ptr<Room>> rooms_;

    dj::YtApi yt_;

    asio::io_context *ioc_;
};

} // namespace dj
