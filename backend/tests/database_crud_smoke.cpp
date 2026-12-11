#include "hotel/database/connection.hpp"
#include "hotel/database/repositories.hpp"

#include <pqxx/pqxx>

#include <algorithm>
#include <chrono>
#include <exception>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>

namespace {

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::string suffix()
{
    const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string value = std::to_string(ticks);
    return value.substr(value.size() > 13 ? value.size() - 13 : 0);
}

} // namespace

int main()
{
    try {
        hotel::database::Connection database;
        pqxx::work transaction{database.get()};

        const auto employee_row = transaction.exec(
            "SELECT employee_id FROM employees ORDER BY employee_id LIMIT 1").one_row();
        const int employee_id = employee_row["employee_id"].as<int>();
        const auto room_type = transaction.exec(
            "SELECT room_type_id, base_rate FROM room_types "
            "WHERE base_rate > 0 ORDER BY room_type_id LIMIT 1").one_row();
        const int room_type_id = room_type["room_type_id"].as<int>();
        const std::string nightly_rate = room_type["base_rate"].as<std::string>();
        const auto dates = transaction.exec(
            "SELECT (CURRENT_DATE + 100)::text AS check_in, "
            "(CURRENT_DATE + 102)::text AS check_out").one_row();

        const std::string unique_suffix = suffix();
        const std::string hotel_code = "SMOKE-" + unique_suffix;
        const std::string guest_national_id = "SMOKE-" + unique_suffix;
        const std::string room_number = "S" + unique_suffix.substr(
            unique_suffix.size() > 9 ? unique_suffix.size() - 9 : 0);

        hotel::database::Hotel hotel{
            0, hotel_code, "CRUD Smoke Hotel", "Temporary test address",
            "Test City", "Test Country", std::nullopt, std::nullopt, true
        };
        hotel::database::HotelRepository hotels;
        hotel.hotel_id = hotels.create(transaction, hotel);
        auto stored_hotel = hotels.findById(transaction, hotel.hotel_id);
        require(stored_hotel.has_value(), "Hotel insert/read failed");
        stored_hotel->hotel_name = "CRUD Smoke Hotel Updated";
        hotels.update(transaction, *stored_hotel);
        const auto listed_hotels = hotels.list(transaction);
        require(
            std::any_of(listed_hotels.begin(), listed_hotels.end(), [&hotel](const auto& item) {
                return item.hotel_id == hotel.hotel_id;
            }),
            "Hotel list failed");

        hotel::database::Room room{
            0, hotel.hotel_id, room_number, 1, room_type_id, "Ready"
        };
        hotel::database::RoomRepository rooms;
        room.room_id = rooms.create(transaction, room);
        auto stored_room = rooms.findById(transaction, room.room_id);
        require(stored_room.has_value(), "Room insert/read failed");
        stored_room->operational_status = "Cleaning";
        rooms.update(transaction, *stored_room);
        const auto listed_rooms = rooms.listByHotel(transaction, hotel.hotel_id);
        require(
            std::any_of(listed_rooms.begin(), listed_rooms.end(), [&room](const auto& item) {
                return item.room_id == room.room_id;
            }),
            "Room list failed");

        hotel::database::Guest guest{
            0, "Smoke", "Guest", guest_national_id, std::nullopt, "+10000000000",
            std::nullopt, std::nullopt, std::nullopt
        };
        hotel::database::GuestRepository guests;
        guest.guest_id = guests.create(transaction, guest);
        auto stored_guest = guests.findById(transaction, guest.guest_id);
        require(stored_guest.has_value(), "Guest insert/read failed");
        stored_guest->phone = "+10000000001";
        guests.update(transaction, *stored_guest);
        const auto listed_guests = guests.list(transaction);
        require(
            std::any_of(listed_guests.begin(), listed_guests.end(), [&guest](const auto& item) {
                return item.guest_id == guest.guest_id;
            }),
            "Guest list failed");

        hotel::database::Reservation reservation{
            0, hotel.hotel_id, guest.guest_id, employee_id,
            dates["check_in"].as<std::string>(),
            dates["check_out"].as<std::string>(),
            1, "Pending", std::nullopt
        };
        hotel::database::ReservationRepository reservations;
        reservation.reservation_id = reservations.create(transaction, reservation);
        reservations.addRoom(
            transaction, hotel.hotel_id, reservation.reservation_id,
            room.room_id, nightly_rate, 1);
        auto stored_reservation = reservations.findById(transaction, reservation.reservation_id);
        require(stored_reservation.has_value(), "Reservation insert/read failed");
        stored_reservation->status = "Confirmed";
        reservations.update(transaction, *stored_reservation);
        const auto listed_reservations = reservations.listByHotel(transaction, hotel.hotel_id);
        require(
            std::any_of(
                listed_reservations.begin(), listed_reservations.end(),
                [&reservation](const auto& item) {
                    return item.reservation_id == reservation.reservation_id;
                }),
            "Reservation list failed");

        const int invoice_id = transaction.exec(
            "INSERT INTO invoices (reservation_id) VALUES ($1) RETURNING invoice_id",
            pqxx::params{reservation.reservation_id}).one_row()["invoice_id"].as<int>();

        hotel::database::Payment payment{
            0, invoice_id, employee_id, "1.00", "Cash", "Pending", std::nullopt
        };
        hotel::database::PaymentRepository payments;
        payment.payment_id = payments.create(transaction, payment);
        auto stored_payment = payments.findById(transaction, payment.payment_id);
        require(stored_payment.has_value(), "Payment insert/read failed");
        stored_payment->status = "Completed";
        payments.update(transaction, *stored_payment);
        require(payments.listByInvoice(transaction, invoice_id).size() == 1, "Payment list failed");

        payments.remove(transaction, payment.payment_id);
        transaction.exec(
            "DELETE FROM invoices WHERE invoice_id = $1",
            pqxx::params{invoice_id});
        reservations.remove(transaction, reservation.reservation_id);
        guests.remove(transaction, guest.guest_id);
        rooms.remove(transaction, room.room_id);
        hotels.remove(transaction, hotel.hotel_id);
        transaction.abort();

        std::cout << "CRUD smoke test passed; all test writes were rolled back.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "CRUD smoke test failed: " << error.what() << '\n';
        return 1;
    }
}
