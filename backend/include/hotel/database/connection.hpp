#pragma once

#include <pqxx/connection>

namespace hotel::database {

class Connection {
public:
    Connection();

    pqxx::connection& get() noexcept;

private:
    pqxx::connection connection_;
};

} // namespace hotel::database
