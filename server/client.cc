#include "client.h"

using namespace dj;

Client::Client(crow::websocket::connection *conn)
    : conn_(conn), last_seen_(Clock::now()) {}

void Client::Touch() { last_seen_ = Clock::now(); }

bool Client::IsExpired(const Clock::time_point &now,
                       const std::chrono::seconds &elapsed) {
    // we went beyond the time limit ;)
    return last_seen_ + elapsed <= now;
}

void Client::Close(const std::string &reason) { conn_->close(reason); }

crow::websocket::connection &Client::conn() const { return *conn_; }
