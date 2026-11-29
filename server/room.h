#pragma once

#include "client.h"
#include "crow_all.h"
#include "message.h"
#include "utils.h"

#include <asio/steady_timer.hpp>
#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace dj {

class Room {
  public:
    Room(const std::string &name, asio::io_context &timer_ioc);
    virtual ~Room();

    void AddClient(crow::websocket::connection &conn);
    void RemoveClient(crow::websocket::connection *conn);
    bool IsEmpty() const;

    void Add(const Video &video);
    void Delete(const std::size_t &index);
    void Clear();
    void Next();
    void Pause();
    void Reorder(const std::vector<int64_t> &q_permut);

    std::string name() const;
    Video current_video() const;
    int ClientCount() const;

  private:
    void GreetLocked(crow::websocket::connection &conn);
    void Broadcast(const msg::OutMessage &msg);
    void Next(const asio::error_code &ec);

    void SendViewersLocked();
    void SendQueueLocked();
    void SendQueueLocked(crow::websocket::connection &conn);
    void SendQueueLocked(Client &client);
    void SendSyncLocked();
    void SendSyncLocked(crow::websocket::connection &conn);
    void SendSyncLocked(Client &client);
    void SendPauseLocked();

    std::mutex mutex_;
    std::string name_;

    // Video related stuff
    Video current_video_;
    Ms start_time_;
    Ms elapsed_time_;
    bool playing_;
    std::deque<dj::Video> queue_;
    asio::steady_timer timer_;

    // clients
    std::unordered_map<crow::websocket::connection *, std::unique_ptr<Client>>
        clients_;
};

} // namespace dj
