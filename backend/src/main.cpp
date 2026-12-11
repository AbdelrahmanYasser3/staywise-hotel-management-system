#include "hotel/database/connection.hpp"

#include <pqxx/pqxx>

#include <exception>
#include <iostream>
#include <string>

int main()
{
    try {
        hotel::database::Connection database;
        pqxx::work transaction{database.get()};
        const pqxx::result result = transaction.exec(
            "SELECT current_database() AS database_name, "
            "current_user AS database_user, "
            "current_setting('server_version') AS server_version");
        const pqxx::row row = result.one_row();

        std::cout << "Connected to PostgreSQL successfully.\n"
                  << "Database: " << row["database_name"].as<std::string>() << '\n'
                  << "User: " << row["database_user"].as<std::string>() << '\n'
                  << "Server version: " << row["server_version"].as<std::string>() << '\n';

        transaction.commit();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Database connection or query failed: " << error.what() << '\n';
        return 1;
    }
}
