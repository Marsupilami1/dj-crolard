#include "client.h"

using namespace dj;

Client::Client(crow::websocket::connection *conn) : conn_(conn) {}

void Client::Close(const std::string &reason) { conn_->close(reason); }

crow::websocket::connection &Client::conn() const { return *conn_; }
