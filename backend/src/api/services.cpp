#include "hotel/api/services.hpp"

#include "hotel/database/repositories.hpp"

#include <pqxx/pqxx>

#include <charconv>
#include <chrono>
#include <cmath>
#include <optional>
#include <regex>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace hotel::api {
namespace {

int parse_id(std::string_view text)
{
    int id{};
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), id);
    if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()
        || id <= 0) {
        throw ApiError(400, "invalid_id", "Resource ID must be a positive integer.");
    }
    return id;
}

std::string required_string(
    const Json::Value& object, const char* field, std::size_t max_length)
{
    if (!object.isObject() || !object.isMember(field) || !object[field].isString()) {
        throw ApiError(400, "invalid_request", std::string(field) + " is required.");
    }
    const std::string value = object[field].asString();
    if (value.empty() || value.size() > max_length) {
        throw ApiError(400, "invalid_request", std::string(field) + " has an invalid length.");
    }
    return value;
}

std::optional<std::string> optional_string(
    const Json::Value& object, const char* field, std::size_t max_length)
{
    if (!object.isMember(field) || object[field].isNull()) {
        return std::nullopt;
    }
    if (!object[field].isString()) {
        throw ApiError(400, "invalid_request", std::string(field) + " must be a string.");
    }
    const std::string value = object[field].asString();
    if (value.size() > max_length) {
        throw ApiError(400, "invalid_request", std::string(field) + " is too long.");
    }
    return value.empty() ? std::nullopt : std::optional<std::string>{value};
}

int required_integer(const Json::Value& object, const char* field, int minimum = 1)
{
    if (!object.isObject() || !object.isMember(field) || !object[field].isInt()) {
        throw ApiError(400, "invalid_request", std::string(field) + " must be an integer.");
    }
    const int value = object[field].asInt();
    if (value < minimum) {
        throw ApiError(400, "invalid_request", std::string(field) + " is out of range.");
    }
    return value;
}

bool valid_date(const std::string& value)
{
    if (value.size() != 10 || value[4] != '-' || value[7] != '-') {
        return false;
    }

    int year_value{};
    unsigned int month_value{};
    unsigned int day_value{};
    const auto year_result = std::from_chars(value.data(), value.data() + 4, year_value);
    const auto month_result = std::from_chars(value.data() + 5, value.data() + 7, month_value);
    const auto day_result = std::from_chars(value.data() + 8, value.data() + 10, day_value);
    if (year_result.ec != std::errc{} || year_result.ptr != value.data() + 4
        || month_result.ec != std::errc{} || month_result.ptr != value.data() + 7
        || day_result.ec != std::errc{} || day_result.ptr != value.data() + 10
        || year_value <= 0) {
        return false;
    }
    return std::chrono::year_month_day{
        std::chrono::year{year_value},
        std::chrono::month{month_value},
        std::chrono::day{day_value}
    }.ok();
}

void validate_email(const std::optional<std::string>& email)
{
    if (email && email->find('@') == std::string::npos) {
        throw ApiError(400, "invalid_request", "email is invalid.");
    }
}

std::string required_money(const Json::Value& object, const char* field)
{
    const std::string value = required_string(object, field, 16);
    static const std::regex pattern{R"(^\d{1,8}(\.\d{1,2})?$)"};
    if (!std::regex_match(value, pattern) || std::stod(value) <= 0.0) {
        throw ApiError(400, "invalid_request", std::string(field) + " must be a positive decimal amount.");
    }
    return value;
}

Json::Value to_json(const database::Hotel& hotel)
{
    Json::Value value;
    value["hotel_id"] = hotel.hotel_id;
    value["hotel_code"] = hotel.hotel_code;
    value["hotel_name"] = hotel.hotel_name;
    value["address"] = hotel.address;
    value["city"] = hotel.city;
    value["country"] = hotel.country;
    value["phone"] = hotel.phone ? Json::Value(*hotel.phone) : Json::Value{};
    value["email"] = hotel.email ? Json::Value(*hotel.email) : Json::Value{};
    value["is_active"] = hotel.is_active;
    return value;
}

Json::Value to_json(const database::Room& room)
{
    Json::Value value;
    value["room_id"] = room.room_id;
    value["hotel_id"] = room.hotel_id;
    value["room_number"] = room.room_number;
    value["floor"] = room.floor;
    value["room_type_id"] = room.room_type_id;
    value["operational_status"] = room.operational_status;
    return value;
}

Json::Value to_json(const database::Guest& guest)
{
    Json::Value value;
    value["guest_id"] = guest.guest_id;
    value["first_name"] = guest.first_name;
    value["last_name"] = guest.last_name;
    value["email"] = guest.email ? Json::Value(*guest.email) : Json::Value{};
    value["phone"] = guest.phone;
    return value;
}

Json::Value to_json(const database::Reservation& reservation, bool include_guest_id = true)
{
    Json::Value value;
    value["reservation_id"] = reservation.reservation_id;
    value["hotel_id"] = reservation.hotel_id;
    if (include_guest_id) {
        value["guest_id"] = reservation.guest_id;
    }
    value["created_by_employee_id"] = reservation.created_by_employee_id;
    value["check_in_date"] = reservation.check_in_date;
    value["check_out_date"] = reservation.check_out_date;
    value["num_guests"] = reservation.num_guests;
    value["status"] = reservation.status;
    if (include_guest_id) {
        value["notes"] = reservation.notes ? Json::Value(*reservation.notes) : Json::Value{};
    }
    return value;
}

Json::Value to_json(const database::Payment& payment)
{
    Json::Value value;
    value["payment_id"] = payment.payment_id;
    value["invoice_id"] = payment.invoice_id;
    value["recorded_by_employee_id"] = payment.recorded_by_employee_id;
    value["amount"] = payment.amount;
    value["payment_method"] = payment.payment_method;
    value["status"] = payment.status;
    return value;
}

database::Hotel hotel_from_json(
    const Json::Value& value, int hotel_id, bool require_active = false)
{
    database::Hotel hotel;
    hotel.hotel_id = hotel_id;
    hotel.hotel_code = required_string(value, "hotel_code", 20);
    static const std::regex hotel_code_pattern{R"(^[A-Z0-9][A-Z0-9_-]{1,19}$)"};
    if (!std::regex_match(hotel.hotel_code, hotel_code_pattern)) {
        throw ApiError(400, "invalid_request", "hotel_code has an invalid format.");
    }
    hotel.hotel_name = required_string(value, "hotel_name", 120);
    hotel.address = required_string(value, "address", 2000);
    hotel.city = required_string(value, "city", 80);
    hotel.country = required_string(value, "country", 80);
    hotel.phone = optional_string(value, "phone", 20);
    hotel.email = optional_string(value, "email", 100);
    validate_email(hotel.email);
    if (require_active && !value.isMember("is_active")) {
        throw ApiError(400, "invalid_request", "is_active is required.");
    }
    if (value.isMember("is_active")) {
        if (!value["is_active"].isBool()) {
            throw ApiError(400, "invalid_request", "is_active must be a boolean.");
        }
        hotel.is_active = value["is_active"].asBool();
    }
    return hotel;
}

database::Room room_from_json(
    const Json::Value& value, int hotel_id, int room_id = 0, bool require_status = false)
{
    database::Room room;
    room.room_id = room_id;
    room.hotel_id = hotel_id;
    room.room_number = required_string(value, "room_number", 10);
    room.floor = required_integer(value, "floor", 0);
    room.room_type_id = required_integer(value, "room_type_id");
    if (require_status && !value.isMember("operational_status")) {
        throw ApiError(400, "invalid_request", "operational_status is required.");
    }
    room.operational_status = require_status
        ? required_string(value, "operational_status", 20)
        : optional_string(value, "operational_status", 20).value_or("Ready");
    if (room.operational_status != "Ready" && room.operational_status != "Cleaning"
        && room.operational_status != "Maintenance"
        && room.operational_status != "Out of Service") {
        throw ApiError(400, "invalid_request", "operational_status is invalid.");
    }
    return room;
}

database::Guest guest_from_json(const Json::Value& value, int guest_id = 0)
{
    database::Guest guest;
    guest.guest_id = guest_id;
    guest.first_name = required_string(value, "first_name", 50);
    guest.last_name = required_string(value, "last_name", 50);
    guest.national_id = required_string(value, "national_id", 20);
    guest.email = optional_string(value, "email", 100);
    guest.phone = required_string(value, "phone", 20);
    guest.nationality = optional_string(value, "nationality", 50);
    guest.date_of_birth = optional_string(value, "date_of_birth", 10);
    guest.address = optional_string(value, "address", 2000);
    validate_email(guest.email);
    if (guest.date_of_birth && !valid_date(*guest.date_of_birth)) {
        throw ApiError(400, "invalid_request", "date_of_birth must use YYYY-MM-DD.");
    }
    return guest;
}

database::Reservation reservation_from_json(
    const Json::Value& value, const Principal& principal, int reservation_id = 0,
    int creator_id = 0, bool require_status = false)
{
    database::Reservation reservation;
    reservation.reservation_id = reservation_id;
    reservation.hotel_id = principal.hotel_id;
    reservation.guest_id = required_integer(value, "guest_id");
    reservation.created_by_employee_id = creator_id > 0 ? creator_id : principal.employee_id;
    reservation.check_in_date = required_string(value, "check_in_date", 10);
    reservation.check_out_date = required_string(value, "check_out_date", 10);
    if (!valid_date(reservation.check_in_date) || !valid_date(reservation.check_out_date)
        || reservation.check_out_date <= reservation.check_in_date) {
        throw ApiError(400, "invalid_request", "Reservation dates must be valid and checkout must follow check-in.");
    }
    reservation.num_guests = required_integer(value, "num_guests");
    reservation.status = require_status
        ? required_string(value, "status", 20)
        : optional_string(value, "status", 20).value_or("Pending");
    if (reservation.status != "Pending" && reservation.status != "Confirmed"
        && reservation.status != "Checked-in" && reservation.status != "Checked-out"
        && reservation.status != "Cancelled") {
        throw ApiError(400, "invalid_request", "status is invalid.");
    }
    reservation.notes = optional_string(value, "notes", 2000);
    return reservation;
}

database::Payment payment_from_json(
    const Json::Value& value, int payment_id, int employee_id)
{
    database::Payment payment;
    payment.payment_id = payment_id;
    payment.invoice_id = required_integer(value, "invoice_id");
    payment.recorded_by_employee_id = employee_id;
    payment.amount = required_money(value, "amount");
    payment.payment_method = required_string(value, "payment_method", 20);
    payment.status = optional_string(value, "status", 20).value_or("Completed");
    if (payment.payment_method != "Cash" && payment.payment_method != "Credit Card"
        && payment.payment_method != "Debit Card"
        && payment.payment_method != "Bank Transfer") {
        throw ApiError(400, "invalid_request", "payment_method is invalid.");
    }
    if (payment.status != "Completed" && payment.status != "Pending"
        && payment.status != "Failed" && payment.status != "Refunded") {
        throw ApiError(400, "invalid_request", "status is invalid.");
    }
    payment.transaction_reference = optional_string(value, "transaction_reference", 50);
    return payment;
}

Json::Value array_of_hotels(
    const std::optional<database::Hotel>& hotel)
{
    Json::Value values{Json::arrayValue};
    if (hotel) {
        values.append(to_json(*hotel));
    }
    return values;
}

template <typename Items, typename Convert>
Json::Value to_array(const Items& items, Convert convert)
{
    Json::Value values{Json::arrayValue};
    for (const auto& item : items) {
        values.append(convert(item));
    }
    return values;
}

} // namespace

ApiService::ApiService(AuthService authentication)
    : authentication_(std::move(authentication))
{
}

LoginResult ApiService::login(
    pqxx::transaction_base& transaction, const Json::Value& request) const
{
    const std::string email = required_string(request, "email", 100);
    const std::string password = required_string(request, "password", 1024);
    return authentication_.login(transaction, email, password);
}

ServiceResponse ApiService::handle(
    pqxx::transaction_base& transaction,
    const Principal& principal,
    std::string_view resource,
    std::string_view action,
    std::string_view resource_id,
    const Json::Value& request) const
{
    const bool hotel_is_active = authentication_.validatePrincipal(transaction, principal);
    if (!hotel_is_active && resource != "hotels") {
        throw ApiError(403, "hotel_inactive", "The assigned hotel is inactive.");
    }
    const int id = resource_id.empty() ? 0 : parse_id(resource_id);

    if (resource == "hotels") {
        database::HotelRepository repository;
        if (action == "GET") {
            if (id != 0 && id != principal.hotel_id) {
                throw ApiError(404, "not_found", "Hotel was not found.");
            }
            const auto hotel = repository.findById(transaction, principal.hotel_id);
            if (!hotel) {
                throw ApiError(404, "not_found", "Hotel was not found.");
            }
            return {200, id == 0 ? array_of_hotels(hotel) : to_json(*hotel)};
        }
        if (action == "POST") {
            throw ApiError(403, "forbidden", "Hotel provisioning is not available in the tenant API.");
        }
        if (id != principal.hotel_id) {
            throw ApiError(404, "not_found", "Hotel was not found.");
        }
        auto hotel = repository.findById(transaction, principal.hotel_id);
        if (!hotel) {
            throw ApiError(404, "not_found", "Hotel was not found.");
        }
        if (action == "PUT") {
            auto updated = hotel_from_json(request, principal.hotel_id, true);
            repository.update(transaction, updated);
            return {200, to_json(updated)};
        }
        hotel->is_active = false;
        repository.update(transaction, *hotel);
        return {204, Json::Value{}};
    }

    if (resource == "rooms") {
        database::RoomRepository repository;
        if (action == "GET" && id == 0) {
            return {
                200,
                to_array(repository.listByHotel(transaction, principal.hotel_id),
                         [](const auto& item) { return to_json(item); })
            };
        }
        if (action == "GET") {
            const auto room = repository.findByIdForHotel(transaction, principal.hotel_id, id);
            if (!room) {
                throw ApiError(404, "not_found", "Room was not found.");
            }
            return {200, to_json(*room)};
        }
        if (action == "POST") {
            const auto room = room_from_json(request, principal.hotel_id);
            const int room_id = repository.create(transaction, room);
            const auto created = repository.findByIdForHotel(transaction, principal.hotel_id, room_id);
            if (!created) {
                throw ApiError(500, "internal_error", "Created room could not be loaded.");
            }
            return {201, to_json(*created)};
        }
        auto room = repository.findByIdForHotel(transaction, principal.hotel_id, id);
        if (!room) {
            throw ApiError(404, "not_found", "Room was not found.");
        }
        if (action == "PUT") {
            auto updated = room_from_json(request, principal.hotel_id, id, true);
            repository.updateForHotel(transaction, updated);
            return {200, to_json(updated)};
        }
        room->operational_status = "Out of Service";
        repository.updateForHotel(transaction, *room);
        return {204, Json::Value{}};
    }

    if (resource == "guests") {
        database::GuestRepository repository;
        if (action == "GET" && id == 0) {
            return {
                200,
                to_array(repository.listByHotel(transaction, principal.hotel_id),
                         [](const auto& item) { return to_json(item); })
            };
        }
        if (action == "GET") {
            const auto guest = repository.findByIdForHotel(transaction, principal.hotel_id, id);
            if (!guest) {
                throw ApiError(404, "not_found", "Guest was not found.");
            }
            return {200, to_json(*guest)};
        }
        if (action == "POST") {
            const auto guest = guest_from_json(request);
            const int guest_id = repository.createForHotel(transaction, principal.hotel_id, guest);
            const auto created = repository.findByIdForHotel(transaction, principal.hotel_id, guest_id);
            if (!created) {
                throw ApiError(500, "internal_error", "Created guest could not be loaded.");
            }
            return {201, to_json(*created)};
        }
        const auto existing = repository.findByIdForHotel(transaction, principal.hotel_id, id);
        if (!existing) {
            throw ApiError(404, "not_found", "Guest was not found.");
        }
        if (action == "PUT") {
            auto updated = guest_from_json(request, id);
            repository.updateForHotel(transaction, principal.hotel_id, updated);
            const auto saved = repository.findByIdForHotel(transaction, principal.hotel_id, id);
            if (!saved) {
                throw ApiError(404, "not_found", "Guest was not found.");
            }
            return {200, to_json(*saved)};
        }
        if (repository.belongsToOtherHotel(transaction, principal.hotel_id, id)) {
            throw ApiError(
                409, "guest_shared", "The guest is associated with another hotel.");
        }
        repository.removeForHotel(transaction, principal.hotel_id, id);
        return {204, Json::Value{}};
    }

    if (resource == "reservations") {
        database::ReservationRepository repository;
        database::GuestRepository guests;
        database::RoomRepository rooms;
        database::InvoiceRepository invoices;
        const bool include_guest_id = principal.role != Role::ServiceStaff;

        if (action == "GET" && id == 0) {
            return {
                200,
                to_array(repository.listByHotel(transaction, principal.hotel_id),
                         [include_guest_id](const auto& item) {
                             return to_json(item, include_guest_id);
                         })
            };
        }
        if (action == "GET") {
            const auto reservation =
                repository.findByIdForHotel(transaction, principal.hotel_id, id);
            if (!reservation) {
                throw ApiError(404, "not_found", "Reservation was not found.");
            }
            return {200, to_json(*reservation, include_guest_id)};
        }
        if (action == "POST") {
            if (!request.isMember("rooms") || !request["rooms"].isArray()
                || request["rooms"].empty()) {
                throw ApiError(400, "invalid_request", "rooms must contain at least one room assignment.");
            }
            auto reservation = reservation_from_json(request, principal);
            if (!guests.findByIdForHotel(
                    transaction, principal.hotel_id, reservation.guest_id)) {
                throw ApiError(404, "not_found", "Guest was not found.");
            }

            struct RoomAssignment {
                int room_id;
                int guests;
                std::string rate;
            };
            std::vector<RoomAssignment> assignments;
            int guests_assigned = 0;
            for (const auto& room_value : request["rooms"]) {
                const int room_id = required_integer(room_value, "room_id");
                const int room_guests = required_integer(room_value, "guests_in_room");
                const auto info = rooms.bookingInfo(transaction, principal.hotel_id, room_id);
                if (!info) {
                    throw ApiError(404, "not_found", "Room was not found.");
                }
                if (info->operational_status != "Ready" || room_guests > info->capacity) {
                    throw ApiError(409, "room_unavailable", "Room is unavailable or has insufficient capacity.");
                }
                guests_assigned += room_guests;
                assignments.push_back({room_id, room_guests, info->nightly_rate});
            }
            if (guests_assigned != reservation.num_guests) {
                throw ApiError(400, "invalid_request", "Room guest assignments must equal num_guests.");
            }

            reservation.reservation_id = repository.create(transaction, reservation);
            for (const auto& assignment : assignments) {
                repository.addRoom(
                    transaction,
                    principal.hotel_id,
                    reservation.reservation_id,
                    assignment.room_id,
                    assignment.rate,
                    assignment.guests);
            }
            const int invoice_id =
                invoices.createForReservation(transaction, reservation.reservation_id);
            Json::Value response = to_json(reservation, include_guest_id);
            response["invoice_id"] = invoice_id;
            return {201, std::move(response)};
        }

        auto existing = repository.findByIdForHotel(transaction, principal.hotel_id, id);
        if (!existing) {
            throw ApiError(404, "not_found", "Reservation was not found.");
        }
        if (action == "PUT") {
            auto updated = reservation_from_json(
                request, principal, id, existing->created_by_employee_id, true);
            if (!guests.findByIdForHotel(transaction, principal.hotel_id, updated.guest_id)) {
                throw ApiError(404, "not_found", "Guest was not found.");
            }
            repository.updateForHotel(transaction, updated);
            return {200, to_json(updated, include_guest_id)};
        }
        if (existing->status != "Pending" && existing->status != "Confirmed") {
            throw ApiError(409, "invalid_transition", "Only pending or confirmed reservations can be cancelled.");
        }
        existing->status = "Cancelled";
        repository.updateForHotel(transaction, *existing);
        return {204, Json::Value{}};
    }

    if (resource == "payments") {
        database::PaymentRepository repository;
        database::InvoiceRepository invoices;
        if (action == "GET" && id == 0) {
            return {
                200,
                to_array(repository.listByHotel(transaction, principal.hotel_id),
                         [](const auto& item) { return to_json(item); })
            };
        }
        if (action == "GET") {
            const auto payment = repository.findByIdForHotel(transaction, principal.hotel_id, id);
            if (!payment) {
                throw ApiError(404, "not_found", "Payment was not found.");
            }
            return {200, to_json(*payment)};
        }
        if (action == "POST") {
            const int invoice_id = required_integer(request, "invoice_id");
            if (!invoices.belongsToHotel(transaction, principal.hotel_id, invoice_id)) {
                throw ApiError(404, "not_found", "Invoice was not found.");
            }
            if (request.isMember("status")) {
                throw ApiError(
                    400, "invalid_request", "Payment status can only be changed with PUT.");
            }
            Json::Value payment_request = request;
            payment_request["status"] = "Completed";
            auto payment = payment_from_json(
                payment_request, 0, principal.employee_id);
            const int payment_id = repository.create(transaction, payment);
            const auto created =
                repository.findByIdForHotel(transaction, principal.hotel_id, payment_id);
            if (!created) {
                throw ApiError(500, "internal_error", "Created payment could not be loaded.");
            }
            return {201, to_json(*created)};
        }

        const auto existing = repository.findByIdForHotel(transaction, principal.hotel_id, id);
        if (!existing) {
            throw ApiError(404, "not_found", "Payment was not found.");
        }
        if (action == "DELETE") {
            if (existing->status == "Refunded") {
                throw ApiError(409, "already_refunded", "Payment is already refunded.");
            }
            repository.refundForHotel(transaction, principal.hotel_id, id);
            return {204, Json::Value{}};
        }

        database::Payment updated = *existing;
        if (principal.role == Role::Accountant) {
            updated.status = required_string(request, "status", 20);
        } else {
            updated.amount = required_money(request, "amount");
            updated.payment_method = required_string(request, "payment_method", 20);
            updated.status = required_string(request, "status", 20);
            updated.transaction_reference =
                optional_string(request, "transaction_reference", 50);
        }
        repository.updateForHotel(transaction, principal.hotel_id, updated);
        const auto saved = repository.findByIdForHotel(transaction, principal.hotel_id, id);
        if (!saved) {
            throw ApiError(404, "not_found", "Payment was not found.");
        }
        return {200, to_json(*saved)};
    }

    throw ApiError(404, "not_found", "Route was not found.");
}

} // namespace hotel::api
