#pragma once

#include <pqxx/transaction_base>

#include <optional>
#include <string>
#include <vector>

namespace hotel::database {

struct Hotel {
    int hotel_id{};
    std::string hotel_code;
    std::string hotel_name;
    std::string address;
    std::string city;
    std::string country;
    std::optional<std::string> phone;
    std::optional<std::string> email;
    bool is_active{true};
};

struct Room {
    int room_id{};
    int hotel_id{};
    std::string room_number;
    int floor{};
    int room_type_id{};
    std::string operational_status{"Ready"};
};

struct BookingRoomInfo {
    std::string nightly_rate;
    int capacity{};
    std::string operational_status;
};

struct Guest {
    int guest_id{};
    std::string first_name;
    std::string last_name;
    std::string national_id;
    std::optional<std::string> email;
    std::string phone;
    std::optional<std::string> nationality;
    std::optional<std::string> date_of_birth;
    std::optional<std::string> address;
};

struct Reservation {
    int reservation_id{};
    int hotel_id{};
    int guest_id{};
    int created_by_employee_id{};
    std::string check_in_date;
    std::string check_out_date;
    int num_guests{};
    std::string status{"Pending"};
    std::optional<std::string> notes;
};

struct Payment {
    int payment_id{};
    int invoice_id{};
    int recorded_by_employee_id{};
    std::string amount;
    std::string payment_method;
    std::string status{"Completed"};
    std::optional<std::string> transaction_reference;
};

class HotelRepository {
public:
    int create(pqxx::transaction_base& transaction, const Hotel& hotel) const;
    std::optional<Hotel> findById(pqxx::transaction_base& transaction, int hotel_id) const;
    std::vector<Hotel> list(pqxx::transaction_base& transaction) const;
    void update(pqxx::transaction_base& transaction, const Hotel& hotel) const;
    void remove(pqxx::transaction_base& transaction, int hotel_id) const;
};

class RoomRepository {
public:
    int create(pqxx::transaction_base& transaction, const Room& room) const;
    std::optional<Room> findById(pqxx::transaction_base& transaction, int room_id) const;
    std::optional<Room> findByIdForHotel(
        pqxx::transaction_base& transaction, int hotel_id, int room_id) const;
    std::optional<BookingRoomInfo> bookingInfo(
        pqxx::transaction_base& transaction, int hotel_id, int room_id) const;
    std::vector<Room> listByHotel(pqxx::transaction_base& transaction, int hotel_id) const;
    void update(pqxx::transaction_base& transaction, const Room& room) const;
    void updateForHotel(pqxx::transaction_base& transaction, const Room& room) const;
    void remove(pqxx::transaction_base& transaction, int room_id) const;
};

class GuestRepository {
public:
    int create(pqxx::transaction_base& transaction, const Guest& guest) const;
    int createForHotel(
        pqxx::transaction_base& transaction, int hotel_id, const Guest& guest) const;
    std::optional<Guest> findById(pqxx::transaction_base& transaction, int guest_id) const;
    std::optional<Guest> findByIdForHotel(
        pqxx::transaction_base& transaction, int hotel_id, int guest_id) const;
    std::vector<Guest> list(pqxx::transaction_base& transaction) const;
    std::vector<Guest> listByHotel(pqxx::transaction_base& transaction, int hotel_id) const;
    bool belongsToOtherHotel(
        pqxx::transaction_base& transaction, int hotel_id, int guest_id) const;
    void update(pqxx::transaction_base& transaction, const Guest& guest) const;
    void updateForHotel(
        pqxx::transaction_base& transaction, int hotel_id, const Guest& guest) const;
    void remove(pqxx::transaction_base& transaction, int guest_id) const;
    void removeForHotel(
        pqxx::transaction_base& transaction, int hotel_id, int guest_id) const;
};

class ReservationRepository {
public:
    int create(pqxx::transaction_base& transaction, const Reservation& reservation) const;
    std::optional<Reservation> findById(pqxx::transaction_base& transaction, int reservation_id) const;
    std::optional<Reservation> findByIdForHotel(
        pqxx::transaction_base& transaction, int hotel_id, int reservation_id) const;
    std::vector<Reservation> listByHotel(pqxx::transaction_base& transaction, int hotel_id) const;
    void update(pqxx::transaction_base& transaction, const Reservation& reservation) const;
    void updateForHotel(pqxx::transaction_base& transaction, const Reservation& reservation) const;
    void addRoom(
        pqxx::transaction_base& transaction,
        int hotel_id,
        int reservation_id,
        int room_id,
        const std::string& nightly_rate,
        int guests_in_room) const;
    void remove(pqxx::transaction_base& transaction, int reservation_id) const;
};

class PaymentRepository {
public:
    int create(pqxx::transaction_base& transaction, const Payment& payment) const;
    std::optional<Payment> findById(pqxx::transaction_base& transaction, int payment_id) const;
    std::optional<Payment> findByIdForHotel(
        pqxx::transaction_base& transaction, int hotel_id, int payment_id) const;
    std::vector<Payment> listByInvoice(pqxx::transaction_base& transaction, int invoice_id) const;
    std::vector<Payment> listByHotel(pqxx::transaction_base& transaction, int hotel_id) const;
    void update(pqxx::transaction_base& transaction, const Payment& payment) const;
    void updateForHotel(pqxx::transaction_base& transaction, int hotel_id, const Payment& payment) const;
    void refundForHotel(pqxx::transaction_base& transaction, int hotel_id, int payment_id) const;
    void remove(pqxx::transaction_base& transaction, int payment_id) const;
};

class InvoiceRepository {
public:
    int createForReservation(
        pqxx::transaction_base& transaction, int reservation_id) const;
    bool belongsToHotel(
        pqxx::transaction_base& transaction, int hotel_id, int invoice_id) const;
};

} // namespace hotel::database
