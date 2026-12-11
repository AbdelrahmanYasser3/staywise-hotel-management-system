#include "hotel/database/repositories.hpp"

#include <pqxx/pqxx>

#include <stdexcept>

namespace hotel::database {
namespace {

std::string value_or_empty(const std::optional<std::string>& value)
{
    return value.value_or("");
}

template <typename Row>
std::optional<std::string> optional_string(const Row& row, const char* column)
{
    if (row[column].is_null()) {
        return std::nullopt;
    }

    return row[column].template as<std::string>();
}

void require_affected_row(const pqxx::result& result, const char* entity)
{
    if (result.affected_rows() == 0) {
        throw std::out_of_range(std::string(entity) + " was not found");
    }
}

template <typename Row>
Hotel read_hotel(const Row& row)
{
    return {
        row["hotel_id"].template as<int>(),
        row["hotel_code"].template as<std::string>(),
        row["hotel_name"].template as<std::string>(),
        row["address"].template as<std::string>(),
        row["city"].template as<std::string>(),
        row["country"].template as<std::string>(),
        optional_string(row, "phone"),
        optional_string(row, "email"),
        row["is_active"].template as<bool>()
    };
}

template <typename Row>
Room read_room(const Row& row)
{
    return {
        row["room_id"].template as<int>(),
        row["hotel_id"].template as<int>(),
        row["room_number"].template as<std::string>(),
        row["floor"].template as<int>(),
        row["room_type_id"].template as<int>(),
        row["operational_status"].template as<std::string>()
    };
}

template <typename Row>
Guest read_guest(const Row& row)
{
    return {
        row["guest_id"].template as<int>(),
        row["first_name"].template as<std::string>(),
        row["last_name"].template as<std::string>(),
        row["national_id"].template as<std::string>(),
        optional_string(row, "email"),
        row["phone"].template as<std::string>(),
        optional_string(row, "nationality"),
        optional_string(row, "date_of_birth"),
        optional_string(row, "address")
    };
}

template <typename Row>
Reservation read_reservation(const Row& row)
{
    return {
        row["reservation_id"].template as<int>(),
        row["hotel_id"].template as<int>(),
        row["guest_id"].template as<int>(),
        row["created_by_employee_id"].template as<int>(),
        row["check_in_date"].template as<std::string>(),
        row["check_out_date"].template as<std::string>(),
        row["num_guests"].template as<int>(),
        row["status"].template as<std::string>(),
        optional_string(row, "notes")
    };
}

template <typename Row>
Payment read_payment(const Row& row)
{
    return {
        row["payment_id"].template as<int>(),
        row["invoice_id"].template as<int>(),
        row["recorded_by_employee_id"].template as<int>(),
        row["amount"].template as<std::string>(),
        row["payment_method"].template as<std::string>(),
        row["status"].template as<std::string>(),
        optional_string(row, "transaction_reference")
    };
}

} // namespace

int HotelRepository::create(pqxx::transaction_base& transaction, const Hotel& hotel) const
{
    return transaction.exec(
        "INSERT INTO hotels (hotel_code, hotel_name, address, city, country, phone, email) "
        "VALUES ($1, $2, $3, $4, $5, NULLIF($6, ''), NULLIF($7, '')) "
        "RETURNING hotel_id",
        pqxx::params{
            hotel.hotel_code, hotel.hotel_name, hotel.address, hotel.city, hotel.country,
            value_or_empty(hotel.phone), value_or_empty(hotel.email)
        }).one_row()["hotel_id"].as<int>();
}

std::optional<Hotel> HotelRepository::findById(
    pqxx::transaction_base& transaction, int hotel_id) const
{
    const auto result = transaction.exec(
        "SELECT hotel_id, hotel_code, hotel_name, address, city, country, phone, email, is_active "
        "FROM hotels WHERE hotel_id = $1",
        pqxx::params{hotel_id});
    if (result.empty()) {
        return std::nullopt;
    }
    return read_hotel(result.one_row());
}

std::vector<Hotel> HotelRepository::list(pqxx::transaction_base& transaction) const
{
    const auto result = transaction.exec(
        "SELECT hotel_id, hotel_code, hotel_name, address, city, country, phone, email, is_active "
        "FROM hotels ORDER BY hotel_name, hotel_id");
    std::vector<Hotel> hotels;
    hotels.reserve(result.size());
    for (const auto& row : result) {
        hotels.push_back(read_hotel(row));
    }
    return hotels;
}

void HotelRepository::update(pqxx::transaction_base& transaction, const Hotel& hotel) const
{
    const auto result = transaction.exec(
        "UPDATE hotels SET hotel_code = $2, hotel_name = $3, address = $4, city = $5, "
        "country = $6, phone = NULLIF($7, ''), email = NULLIF($8, ''), is_active = $9 "
        "WHERE hotel_id = $1",
        pqxx::params{
            hotel.hotel_id, hotel.hotel_code, hotel.hotel_name, hotel.address, hotel.city,
            hotel.country, value_or_empty(hotel.phone), value_or_empty(hotel.email), hotel.is_active
        });
    require_affected_row(result, "Hotel");
}

void HotelRepository::remove(pqxx::transaction_base& transaction, int hotel_id) const
{
    const auto result = transaction.exec(
        "DELETE FROM hotels WHERE hotel_id = $1",
        pqxx::params{hotel_id});
    require_affected_row(result, "Hotel");
}

int RoomRepository::create(pqxx::transaction_base& transaction, const Room& room) const
{
    return transaction.exec(
        "INSERT INTO rooms (hotel_id, room_number, floor, room_type_id, operational_status) "
        "VALUES ($1, $2, $3, $4, $5) RETURNING room_id",
        pqxx::params{
            room.hotel_id, room.room_number, room.floor, room.room_type_id,
            room.operational_status
        }).one_row()["room_id"].as<int>();
}

std::optional<Room> RoomRepository::findById(
    pqxx::transaction_base& transaction, int room_id) const
{
    const auto result = transaction.exec(
        "SELECT room_id, hotel_id, room_number, floor, room_type_id, operational_status "
        "FROM rooms WHERE room_id = $1",
        pqxx::params{room_id});
    if (result.empty()) {
        return std::nullopt;
    }
    return read_room(result.one_row());
}

std::optional<Room> RoomRepository::findByIdForHotel(
    pqxx::transaction_base& transaction, int hotel_id, int room_id) const
{
    const auto result = transaction.exec(
        "SELECT room_id, hotel_id, room_number, floor, room_type_id, operational_status "
        "FROM rooms WHERE hotel_id = $1 AND room_id = $2",
        pqxx::params{hotel_id, room_id});
    if (result.empty()) {
        return std::nullopt;
    }
    return read_room(result.one_row());
}

std::optional<BookingRoomInfo> RoomRepository::bookingInfo(
    pqxx::transaction_base& transaction, int hotel_id, int room_id) const
{
    const auto result = transaction.exec(
        "SELECT rt.base_rate, rt.capacity, rm.operational_status "
        "FROM rooms rm JOIN room_types rt ON rt.room_type_id = rm.room_type_id "
        "WHERE rm.hotel_id = $1 AND rm.room_id = $2",
        pqxx::params{hotel_id, room_id});
    if (result.empty()) {
        return std::nullopt;
    }

    const auto row = result.one_row();
    return BookingRoomInfo{
        row["base_rate"].as<std::string>(),
        row["capacity"].as<int>(),
        row["operational_status"].as<std::string>()
    };
}

std::vector<Room> RoomRepository::listByHotel(
    pqxx::transaction_base& transaction, int hotel_id) const
{
    const auto result = transaction.exec(
        "SELECT room_id, hotel_id, room_number, floor, room_type_id, operational_status "
        "FROM rooms WHERE hotel_id = $1 ORDER BY room_number",
        pqxx::params{hotel_id});
    std::vector<Room> rooms;
    rooms.reserve(result.size());
    for (const auto& row : result) {
        rooms.push_back(read_room(row));
    }
    return rooms;
}

void RoomRepository::update(pqxx::transaction_base& transaction, const Room& room) const
{
    const auto result = transaction.exec(
        "UPDATE rooms SET hotel_id = $2, room_number = $3, floor = $4, room_type_id = $5, "
        "operational_status = $6 WHERE room_id = $1",
        pqxx::params{
            room.room_id, room.hotel_id, room.room_number, room.floor,
            room.room_type_id, room.operational_status
        });
    require_affected_row(result, "Room");
}

void RoomRepository::updateForHotel(pqxx::transaction_base& transaction, const Room& room) const
{
    const auto result = transaction.exec(
        "UPDATE rooms SET room_number = $3, floor = $4, room_type_id = $5, "
        "operational_status = $6 WHERE hotel_id = $2 AND room_id = $1",
        pqxx::params{
            room.room_id, room.hotel_id, room.room_number, room.floor,
            room.room_type_id, room.operational_status
        });
    require_affected_row(result, "Room");
}

void RoomRepository::remove(pqxx::transaction_base& transaction, int room_id) const
{
    const auto result = transaction.exec(
        "DELETE FROM rooms WHERE room_id = $1",
        pqxx::params{room_id});
    require_affected_row(result, "Room");
}

int GuestRepository::create(pqxx::transaction_base& transaction, const Guest& guest) const
{
    return transaction.exec(
        "INSERT INTO guests "
        "(first_name, last_name, national_id, email, phone, nationality, date_of_birth, address) "
        "VALUES ($1, $2, $3, NULLIF($4, ''), $5, NULLIF($6, ''), NULLIF($7, '')::date, "
        "NULLIF($8, '')) RETURNING guest_id",
        pqxx::params{
            guest.first_name, guest.last_name, guest.national_id, value_or_empty(guest.email),
            guest.phone, value_or_empty(guest.nationality), value_or_empty(guest.date_of_birth),
            value_or_empty(guest.address)
        }).one_row()["guest_id"].as<int>();
}

int GuestRepository::createForHotel(
    pqxx::transaction_base& transaction, int hotel_id, const Guest& guest) const
{
    const int guest_id = create(transaction, guest);
    transaction.exec(
        "INSERT INTO hotel_guests (hotel_id, guest_id) VALUES ($1, $2)",
        pqxx::params{hotel_id, guest_id});
    return guest_id;
}

std::optional<Guest> GuestRepository::findById(
    pqxx::transaction_base& transaction, int guest_id) const
{
    const auto result = transaction.exec(
        "SELECT guest_id, first_name, last_name, national_id, email, phone, nationality, "
        "date_of_birth, address FROM guests WHERE guest_id = $1",
        pqxx::params{guest_id});
    if (result.empty()) {
        return std::nullopt;
    }
    return read_guest(result.one_row());
}

std::optional<Guest> GuestRepository::findByIdForHotel(
    pqxx::transaction_base& transaction, int hotel_id, int guest_id) const
{
    const auto result = transaction.exec(
        "SELECT g.guest_id, g.first_name, g.last_name, g.national_id, g.email, g.phone, "
        "g.nationality, g.date_of_birth, g.address "
        "FROM guests g JOIN hotel_guests hg ON hg.guest_id = g.guest_id "
        "WHERE hg.hotel_id = $1 AND g.guest_id = $2",
        pqxx::params{hotel_id, guest_id});
    if (result.empty()) {
        return std::nullopt;
    }
    return read_guest(result.one_row());
}

std::vector<Guest> GuestRepository::list(pqxx::transaction_base& transaction) const
{
    const auto result = transaction.exec(
        "SELECT guest_id, first_name, last_name, national_id, email, phone, nationality, "
        "date_of_birth, address FROM guests ORDER BY last_name, first_name, guest_id");
    std::vector<Guest> guests;
    guests.reserve(result.size());
    for (const auto& row : result) {
        guests.push_back(read_guest(row));
    }
    return guests;
}

std::vector<Guest> GuestRepository::listByHotel(
    pqxx::transaction_base& transaction, int hotel_id) const
{
    const auto result = transaction.exec(
        "SELECT g.guest_id, g.first_name, g.last_name, g.national_id, g.email, g.phone, "
        "g.nationality, g.date_of_birth, g.address "
        "FROM guests g JOIN hotel_guests hg ON hg.guest_id = g.guest_id "
        "WHERE hg.hotel_id = $1 ORDER BY g.last_name, g.first_name, g.guest_id",
        pqxx::params{hotel_id});
    std::vector<Guest> guests;
    guests.reserve(result.size());
    for (const auto& row : result) {
        guests.push_back(read_guest(row));
    }
    return guests;
}

bool GuestRepository::belongsToOtherHotel(
    pqxx::transaction_base& transaction, int hotel_id, int guest_id) const
{
    return !transaction.exec(
        "SELECT 1 FROM hotel_guests "
        "WHERE guest_id = $1 AND hotel_id <> $2 LIMIT 1",
        pqxx::params{guest_id, hotel_id}).empty();
}

void GuestRepository::update(pqxx::transaction_base& transaction, const Guest& guest) const
{
    const auto result = transaction.exec(
        "UPDATE guests SET first_name = $2, last_name = $3, national_id = $4, "
        "email = NULLIF($5, ''), phone = $6, nationality = NULLIF($7, ''), "
        "date_of_birth = NULLIF($8, '')::date, address = NULLIF($9, '') "
        "WHERE guest_id = $1",
        pqxx::params{
            guest.guest_id, guest.first_name, guest.last_name, guest.national_id,
            value_or_empty(guest.email), guest.phone, value_or_empty(guest.nationality),
            value_or_empty(guest.date_of_birth), value_or_empty(guest.address)
        });
    require_affected_row(result, "Guest");
}

void GuestRepository::updateForHotel(
    pqxx::transaction_base& transaction, int hotel_id, const Guest& guest) const
{
    const auto result = transaction.exec(
        "UPDATE guests SET first_name = $3, last_name = $4, national_id = $5, "
        "email = NULLIF($6, ''), phone = $7, nationality = NULLIF($8, ''), "
        "date_of_birth = NULLIF($9, '')::date, address = NULLIF($10, '') "
        "WHERE guest_id = $2 AND EXISTS "
        "(SELECT 1 FROM hotel_guests WHERE hotel_id = $1 AND guest_id = $2)",
        pqxx::params{
            hotel_id, guest.guest_id, guest.first_name, guest.last_name, guest.national_id,
            value_or_empty(guest.email), guest.phone, value_or_empty(guest.nationality),
            value_or_empty(guest.date_of_birth), value_or_empty(guest.address)
        });
    require_affected_row(result, "Guest");
}

void GuestRepository::remove(pqxx::transaction_base& transaction, int guest_id) const
{
    const auto result = transaction.exec(
        "DELETE FROM guests WHERE guest_id = $1",
        pqxx::params{guest_id});
    require_affected_row(result, "Guest");
}

void GuestRepository::removeForHotel(
    pqxx::transaction_base& transaction, int hotel_id, int guest_id) const
{
    const auto result = transaction.exec(
        "DELETE FROM guests g WHERE g.guest_id = $2 "
        "AND EXISTS (SELECT 1 FROM hotel_guests hg "
        "            WHERE hg.hotel_id = $1 AND hg.guest_id = g.guest_id) "
        "AND NOT EXISTS (SELECT 1 FROM hotel_guests other "
        "                WHERE other.guest_id = g.guest_id AND other.hotel_id <> $1)",
        pqxx::params{hotel_id, guest_id});
    require_affected_row(result, "Guest");
}

int ReservationRepository::create(
    pqxx::transaction_base& transaction, const Reservation& reservation) const
{
    return transaction.exec(
        "INSERT INTO reservations "
        "(hotel_id, guest_id, created_by_employee_id, check_in_date, check_out_date, "
        "num_guests, status, notes) "
        "VALUES ($1, $2, $3, $4::date, $5::date, $6, $7, NULLIF($8, '')) "
        "RETURNING reservation_id",
        pqxx::params{
            reservation.hotel_id, reservation.guest_id, reservation.created_by_employee_id,
            reservation.check_in_date, reservation.check_out_date, reservation.num_guests,
            reservation.status, value_or_empty(reservation.notes)
        }).one_row()["reservation_id"].as<int>();
}

std::optional<Reservation> ReservationRepository::findById(
    pqxx::transaction_base& transaction, int reservation_id) const
{
    const auto result = transaction.exec(
        "SELECT reservation_id, hotel_id, guest_id, created_by_employee_id, check_in_date, "
        "check_out_date, num_guests, status, notes FROM reservations WHERE reservation_id = $1",
        pqxx::params{reservation_id});
    if (result.empty()) {
        return std::nullopt;
    }
    return read_reservation(result.one_row());
}

std::optional<Reservation> ReservationRepository::findByIdForHotel(
    pqxx::transaction_base& transaction, int hotel_id, int reservation_id) const
{
    const auto result = transaction.exec(
        "SELECT reservation_id, hotel_id, guest_id, created_by_employee_id, check_in_date, "
        "check_out_date, num_guests, status, notes FROM reservations "
        "WHERE hotel_id = $1 AND reservation_id = $2",
        pqxx::params{hotel_id, reservation_id});
    if (result.empty()) {
        return std::nullopt;
    }
    return read_reservation(result.one_row());
}

std::vector<Reservation> ReservationRepository::listByHotel(
    pqxx::transaction_base& transaction, int hotel_id) const
{
    const auto result = transaction.exec(
        "SELECT reservation_id, hotel_id, guest_id, created_by_employee_id, check_in_date, "
        "check_out_date, num_guests, status, notes FROM reservations "
        "WHERE hotel_id = $1 ORDER BY check_in_date, reservation_id",
        pqxx::params{hotel_id});
    std::vector<Reservation> reservations;
    reservations.reserve(result.size());
    for (const auto& row : result) {
        reservations.push_back(read_reservation(row));
    }
    return reservations;
}

void ReservationRepository::update(
    pqxx::transaction_base& transaction, const Reservation& reservation) const
{
    const auto result = transaction.exec(
        "UPDATE reservations SET hotel_id = $2, guest_id = $3, created_by_employee_id = $4, "
        "check_in_date = $5::date, check_out_date = $6::date, num_guests = $7, "
        "status = $8, notes = NULLIF($9, '') WHERE reservation_id = $1",
        pqxx::params{
            reservation.reservation_id, reservation.hotel_id, reservation.guest_id,
            reservation.created_by_employee_id, reservation.check_in_date,
            reservation.check_out_date, reservation.num_guests, reservation.status,
            value_or_empty(reservation.notes)
        });
    require_affected_row(result, "Reservation");
}

void ReservationRepository::updateForHotel(
    pqxx::transaction_base& transaction, const Reservation& reservation) const
{
    const auto result = transaction.exec(
        "UPDATE reservations SET guest_id = $3, created_by_employee_id = $4, "
        "check_in_date = $5::date, check_out_date = $6::date, num_guests = $7, "
        "status = $8, notes = NULLIF($9, '') "
        "WHERE hotel_id = $2 AND reservation_id = $1",
        pqxx::params{
            reservation.reservation_id, reservation.hotel_id, reservation.guest_id,
            reservation.created_by_employee_id, reservation.check_in_date,
            reservation.check_out_date, reservation.num_guests, reservation.status,
            value_or_empty(reservation.notes)
        });
    require_affected_row(result, "Reservation");
}

void ReservationRepository::addRoom(
    pqxx::transaction_base& transaction,
    int hotel_id,
    int reservation_id,
    int room_id,
    const std::string& nightly_rate,
    int guests_in_room) const
{
    transaction.exec(
        "INSERT INTO reservation_rooms "
        "(hotel_id, reservation_id, room_id, nightly_rate_at_booking, guests_in_room) "
        "VALUES ($1, $2, $3, $4, $5)",
        pqxx::params{hotel_id, reservation_id, room_id, nightly_rate, guests_in_room});
}

void ReservationRepository::remove(
    pqxx::transaction_base& transaction, int reservation_id) const
{
    const auto result = transaction.exec(
        "DELETE FROM reservations WHERE reservation_id = $1",
        pqxx::params{reservation_id});
    require_affected_row(result, "Reservation");
}

int PaymentRepository::create(pqxx::transaction_base& transaction, const Payment& payment) const
{
    return transaction.exec(
        "INSERT INTO payments "
        "(invoice_id, recorded_by_employee_id, amount, payment_method, status, "
        "transaction_reference) "
        "VALUES ($1, $2, $3, $4, $5, NULLIF($6, '')) RETURNING payment_id",
        pqxx::params{
            payment.invoice_id, payment.recorded_by_employee_id, payment.amount,
            payment.payment_method, payment.status, value_or_empty(payment.transaction_reference)
        }).one_row()["payment_id"].as<int>();
}

std::optional<Payment> PaymentRepository::findById(
    pqxx::transaction_base& transaction, int payment_id) const
{
    const auto result = transaction.exec(
        "SELECT payment_id, invoice_id, recorded_by_employee_id, amount, payment_method, status, "
        "transaction_reference FROM payments WHERE payment_id = $1",
        pqxx::params{payment_id});
    if (result.empty()) {
        return std::nullopt;
    }
    return read_payment(result.one_row());
}

std::optional<Payment> PaymentRepository::findByIdForHotel(
    pqxx::transaction_base& transaction, int hotel_id, int payment_id) const
{
    const auto result = transaction.exec(
        "SELECT p.payment_id, p.invoice_id, p.recorded_by_employee_id, p.amount, "
        "p.payment_method, p.status, p.transaction_reference "
        "FROM payments p JOIN invoices i ON i.invoice_id = p.invoice_id "
        "JOIN reservations r ON r.reservation_id = i.reservation_id "
        "WHERE r.hotel_id = $1 AND p.payment_id = $2",
        pqxx::params{hotel_id, payment_id});
    if (result.empty()) {
        return std::nullopt;
    }
    return read_payment(result.one_row());
}

std::vector<Payment> PaymentRepository::listByInvoice(
    pqxx::transaction_base& transaction, int invoice_id) const
{
    const auto result = transaction.exec(
        "SELECT payment_id, invoice_id, recorded_by_employee_id, amount, payment_method, status, "
        "transaction_reference FROM payments WHERE invoice_id = $1 ORDER BY paid_at, payment_id",
        pqxx::params{invoice_id});
    std::vector<Payment> payments;
    payments.reserve(result.size());
    for (const auto& row : result) {
        payments.push_back(read_payment(row));
    }
    return payments;
}

std::vector<Payment> PaymentRepository::listByHotel(
    pqxx::transaction_base& transaction, int hotel_id) const
{
    const auto result = transaction.exec(
        "SELECT p.payment_id, p.invoice_id, p.recorded_by_employee_id, p.amount, "
        "p.payment_method, p.status, p.transaction_reference "
        "FROM payments p JOIN invoices i ON i.invoice_id = p.invoice_id "
        "JOIN reservations r ON r.reservation_id = i.reservation_id "
        "WHERE r.hotel_id = $1 ORDER BY p.paid_at, p.payment_id",
        pqxx::params{hotel_id});
    std::vector<Payment> payments;
    payments.reserve(result.size());
    for (const auto& row : result) {
        payments.push_back(read_payment(row));
    }
    return payments;
}

void PaymentRepository::update(pqxx::transaction_base& transaction, const Payment& payment) const
{
    const auto result = transaction.exec(
        "UPDATE payments SET invoice_id = $2, recorded_by_employee_id = $3, amount = $4, "
        "payment_method = $5, status = $6, transaction_reference = NULLIF($7, '') "
        "WHERE payment_id = $1",
        pqxx::params{
            payment.payment_id, payment.invoice_id, payment.recorded_by_employee_id,
            payment.amount, payment.payment_method, payment.status,
            value_or_empty(payment.transaction_reference)
        });
    require_affected_row(result, "Payment");
}

void PaymentRepository::updateForHotel(
    pqxx::transaction_base& transaction, int hotel_id, const Payment& payment) const
{
    const auto result = transaction.exec(
        "UPDATE payments p SET amount = $3, payment_method = $4, status = $5, "
        "transaction_reference = NULLIF($6, '') "
        "FROM invoices i, reservations r "
        "WHERE p.payment_id = $1 AND p.invoice_id = i.invoice_id "
        "AND i.reservation_id = r.reservation_id AND r.hotel_id = $2",
        pqxx::params{
            payment.payment_id, hotel_id, payment.amount, payment.payment_method,
            payment.status, value_or_empty(payment.transaction_reference)
        });
    require_affected_row(result, "Payment");
}

void PaymentRepository::refundForHotel(
    pqxx::transaction_base& transaction, int hotel_id, int payment_id) const
{
    const auto result = transaction.exec(
        "UPDATE payments p SET status = 'Refunded' "
        "FROM invoices i, reservations r "
        "WHERE p.payment_id = $1 AND p.invoice_id = i.invoice_id "
        "AND i.reservation_id = r.reservation_id AND r.hotel_id = $2 "
        "AND p.status <> 'Refunded'",
        pqxx::params{payment_id, hotel_id});
    require_affected_row(result, "Payment");
}

void PaymentRepository::remove(pqxx::transaction_base& transaction, int payment_id) const
{
    const auto result = transaction.exec(
        "DELETE FROM payments WHERE payment_id = $1",
        pqxx::params{payment_id});
    require_affected_row(result, "Payment");
}

int InvoiceRepository::createForReservation(
    pqxx::transaction_base& transaction, int reservation_id) const
{
    return transaction.exec(
        "INSERT INTO invoices (reservation_id) VALUES ($1) RETURNING invoice_id",
        pqxx::params{reservation_id}).one_row()["invoice_id"].as<int>();
}

bool InvoiceRepository::belongsToHotel(
    pqxx::transaction_base& transaction, int hotel_id, int invoice_id) const
{
    return !transaction.exec(
        "SELECT 1 FROM invoices i JOIN reservations r ON r.reservation_id = i.reservation_id "
        "WHERE r.hotel_id = $1 AND i.invoice_id = $2",
        pqxx::params{hotel_id, invoice_id}).empty();
}

} // namespace hotel::database
