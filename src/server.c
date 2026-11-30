
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <errno.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include "server.h"
#include "employee.h"
#include "attendance.h"
#include "payroll.h"

#define BUFFER_SIZE 8192

void send_response(int client, const char *status,
                   const char *type, const char *body)
{
    char header[512];

    int length = snprintf(header, sizeof(header),
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n\r\n",
        status, type, strlen(body));

    write(client, header, length);
    write(client, body, strlen(body));
}

void decode_url(char *text)
{
    char *src = text;
    char *dst = text;

    while (*src) {
        if (*src == '+') {
            *dst++ = ' ';
            src++;
        }
        else if (*src == '%' &&
                 isxdigit((unsigned char)src[1]) &&
                 isxdigit((unsigned char)src[2])) {
            char hex[3] = {src[1], src[2], '\0'};
            *dst++ = (char)strtol(hex, NULL, 16);
            src += 3;
        }
        else {
            *dst++ = *src++;
        }
    }

    *dst = '\0';
}

int get_field(char *body, const char *key,
              char *output, size_t size)
{
    char *copy = strdup(body);

    if (!copy)
        return 0;

    char *saveptr = NULL;
    char *pair = strtok_r(copy, "&", &saveptr);
    int found = 0;

    while (pair) {
        char *equals = strchr(pair, '=');

        if (equals) {
            *equals = '\0';

            decode_url(pair);
            decode_url(equals + 1);

            if (strcmp(pair, key) == 0) {
                snprintf(output, size, "%s", equals + 1);
                found = 1;
                break;
            }
        }

        pair = strtok_r(NULL, "&", &saveptr);
    }

    free(copy);
    return found;
}

int valid_field(const char *value)
{
    return value[0] != '\0' &&
           !strchr(value, '|') &&
           !strchr(value, '\n') &&
           !strchr(value, '\r');
}

void start_server(int port)
{
    int server_fd, client_fd;
    struct sockaddr_in address;
    int opt = 1;
    char buffer[BUFFER_SIZE];

    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        perror("Socket creation failed");
        return;
    }

    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
               &opt, sizeof(opt));

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr *)&address,
             sizeof(address)) < 0) {
        perror("Bind failed");
        close(server_fd);
        return;
    }

    if (listen(server_fd, 10) < 0) {
        perror("Listen failed");
        close(server_fd);
        return;
    }

    printf("Payroll Dashboard running at http://localhost:%d\n", port);

    while (1) {
        client_fd = accept(server_fd, NULL, NULL);

        if (client_fd < 0)
            continue;

        memset(buffer, 0, sizeof(buffer));

        ssize_t received = read(client_fd, buffer,
                                sizeof(buffer) - 1);

        if (received <= 0) {
            close(client_fd);
            continue;
        }

        char method[16] = "";
        char path[512] = "";

        sscanf(buffer, "%15s %511s", method, path);

        char *header_end = strstr(buffer, "\r\n\r\n");

        if (!header_end) {
            send_response(client_fd, "400 Bad Request",
                          "text/plain", "Invalid request");
            close(client_fd);
            continue;
        }

        /* ATTENDANCE REGISTRATION */

        if (strcmp(method, "POST") == 0 &&
            strcmp(path, "/api/attendance") == 0) {

            char *length_header = strstr(buffer, "Content-Length:");

            if (!length_header) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Missing content length");
                close(client_fd);
                continue;
            }

            int content_length = atoi(length_header + 15);
            int header_length = (int)(header_end + 4 - buffer);
            int body_received = (int)received - header_length;

            if (content_length <= 0 ||
                content_length > 6000 ||
                body_received < 0 ||
                header_length + content_length >= BUFFER_SIZE) {

                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Invalid form data");
                close(client_fd);
                continue;
            }

            while (body_received < content_length) {
                ssize_t n = read(client_fd,
                    buffer + header_length + body_received,
                    content_length - body_received);

                if (n <= 0)
                    break;

                body_received += (int)n;
            }

            if (body_received != content_length) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Incomplete form data");
                close(client_fd);
                continue;
            }

            buffer[header_length + content_length] = '\0';

            char *body = buffer + header_length;

            char id[100] = "";
            char date[20] = "";
            char check_in[20] = "";
            char check_out[20] = "";
            char status[30] = "";

            int valid =
                get_field(body, "employee_id", id, sizeof(id)) &&
                get_field(body, "date", date, sizeof(date)) &&
                get_field(body, "check_in", check_in, sizeof(check_in)) &&
                get_field(body, "check_out", check_out, sizeof(check_out)) &&
                get_field(body, "status", status, sizeof(status));

            if (!valid ||
                !valid_field(id) ||
                !valid_field(date) ||
                !valid_field(check_in) ||
                !valid_field(check_out) ||
                !valid_field(status)) {

                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Invalid attendance details");
            }
            else {
                int result = save_attendance(
                    id, date, check_in, check_out, status
                );

                if (result == 1) {
                    send_response(client_fd, "200 OK",
                                  "text/plain",
                                  "Attendance saved successfully");
                }
                else if (result == -1) {
                    send_response(client_fd, "409 Conflict",
                                  "text/plain",
                                  "Attendance already exists for this date");
                }
                else {
                    send_response(client_fd, "400 Bad Request",
                                  "text/plain",
                                  "Could not save attendance");
                }
            }
        }

        /* EMPLOYEE REGISTRATION */

        else if (strcmp(method, "POST") == 0 &&
                 strcmp(path, "/api/employees") == 0) {

            char *length_header = strstr(buffer, "Content-Length:");

            if (!length_header) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Missing content length");
                close(client_fd);
                continue;
            }

            int content_length = atoi(length_header + 15);
            int header_length = (int)(header_end + 4 - buffer);
            int body_received = (int)received - header_length;

            if (content_length <= 0 ||
                content_length > 6000 ||
                body_received < 0 ||
                header_length + content_length >= BUFFER_SIZE) {

                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Invalid form data");
                close(client_fd);
                continue;
            }

            while (body_received < content_length) {
                ssize_t n = read(client_fd,
                    buffer + header_length + body_received,
                    content_length - body_received);

                if (n <= 0)
                    break;

                body_received += (int)n;
            }

            if (body_received != content_length) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Incomplete form data");
                close(client_fd);
                continue;
            }

            buffer[header_length + content_length] = '\0';

            char *body = buffer + header_length;

            char id[100] = "";
            char name[150] = "";
            char email[150] = "";
            char department[100] = "";
            char salary_text[50] = "";

            int valid =
                get_field(body, "employee_id", id, sizeof(id)) &&
                get_field(body, "name", name, sizeof(name)) &&
                get_field(body, "email", email, sizeof(email)) &&
                get_field(body, "department", department, sizeof(department)) &&
                get_field(body, "salary", salary_text, sizeof(salary_text));

            char *endptr;
            errno = 0;
            double salary = strtod(salary_text, &endptr);

            if (!valid ||
                !valid_field(id) ||
                !valid_field(name) ||
                !valid_field(email) ||
                !valid_field(department) ||
                !valid_field(salary_text) ||
                errno == ERANGE ||
                endptr == salary_text ||
                *endptr != '\0' ||
                salary <= 0) {

                send_response(client_fd, "400 Bad Request",
                              "text/plain",
                              "Please enter valid employee details.");
            }
            else if (save_employee(id, name, email,
                                   department, salary)) {

                const char *response =
                    "HTTP/1.1 303 See Other\r\n"
                    "Location: /pages/employees.html\r\n"
                    "Content-Length: 0\r\n"
                    "Connection: close\r\n\r\n";

                write(client_fd, response, strlen(response));
            }
            else {
                send_response(client_fd, "500 Internal Server Error",
                              "text/plain", "Could not save employee.");
            }
        }

                /* SAVE PAYROLL RECORD */

        else if (strcmp(method, "POST") == 0 &&
                 strcmp(path, "/api/payroll") == 0) {

            char *length_header = strstr(buffer, "Content-Length:");

            if (!length_header) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Missing content length");
                close(client_fd);
                continue;
            }

            int content_length = atoi(length_header + 15);
            int header_length = (int)(header_end + 4 - buffer);
            int body_received = (int)received - header_length;

            if (content_length <= 0 ||
                content_length > 6000 ||
                body_received < 0 ||
                header_length + content_length >= BUFFER_SIZE) {

                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Invalid payroll data");
                close(client_fd);
                continue;
            }

            while (body_received < content_length) {
                ssize_t n = read(client_fd,
                    buffer + header_length + body_received,
                    content_length - body_received);

                if (n <= 0)
                    break;

                body_received += (int)n;
            }

            if (body_received != content_length) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Incomplete payroll data");
                close(client_fd);
                continue;
            }

            buffer[header_length + content_length] = '\0';
            char *body = buffer + header_length;

            char id[100] = "";
            char month[30] = "";
            char basic_text[50] = "";
            char allowance_text[50] = "";
            char deduction_text[50] = "";
            char net_text[50] = "";
            char status[30] = "";

            int valid =
                get_field(body, "employee_id", id, sizeof(id)) &&
                get_field(body, "month", month, sizeof(month)) &&
                get_field(body, "basic_salary", basic_text, sizeof(basic_text)) &&
                get_field(body, "allowances", allowance_text, sizeof(allowance_text)) &&
                get_field(body, "deductions", deduction_text, sizeof(deduction_text)) &&
                get_field(body, "net_salary", net_text, sizeof(net_text)) &&
                get_field(body, "payment_status", status, sizeof(status));

            char *end;
            errno = 0;
            double basic = strtod(basic_text, &end);
            int basic_valid = end != basic_text && *end == '\0' && errno != ERANGE;

            errno = 0;
            double allowances = strtod(allowance_text, &end);
            int allowance_valid = end != allowance_text && *end == '\0' && errno != ERANGE;

            errno = 0;
            double deductions = strtod(deduction_text, &end);
            int deduction_valid = end != deduction_text && *end == '\0' && errno != ERANGE;

            errno = 0;
            double net = strtod(net_text, &end);
            int net_valid = end != net_text && *end == '\0' && errno != ERANGE;

            if (!valid ||
                !valid_field(id) ||
                !valid_field(month) ||
                !basic_valid || !allowance_valid ||
                !deduction_valid || !net_valid) {

                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Invalid payroll details");
            }
            else {
                int result = save_payroll(
                    id, month, basic, allowances,
                    deductions, net, status
                );

                if (result) {
                    send_response(client_fd, "200 OK",
                                  "text/plain", "Payroll saved successfully");
                }
                else {
                    send_response(client_fd, "400 Bad Request",
                                  "text/plain", "Could not save payroll");
                }
            }
        }

        /* GET PAYROLL RECORDS */

        else if (strcmp(method, "GET") == 0 &&
                 strcmp(path, "/api/payroll") == 0) {

            FILE *file = fopen("data/payroll.txt", "r");

            if (!file) {
                send_response(client_fd, "200 OK",
                              "text/plain", "");
            }
            else {
                char records[6000] = "";
                char line[512];

                while (fgets(line, sizeof(line), file)) {
                    strncat(records, line,
                            sizeof(records) - strlen(records) - 1);
                }

                fclose(file);

                send_response(client_fd, "200 OK",
                              "text/plain", records);
            }
        }
	        /* UPDATE EMPLOYEE */

        else if (strcmp(method, "POST") == 0 &&
                 strcmp(path, "/api/employees/update") == 0) {

            char *length_header = strstr(buffer, "Content-Length:");

            if (!length_header) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Missing content length");
                close(client_fd);
                continue;
            }

            int content_length = atoi(length_header + 15);
            int header_length = (int)(header_end + 4 - buffer);
            int body_received = (int)received - header_length;

            if (content_length <= 0 ||
                content_length > 6000 ||
                body_received < 0 ||
                header_length + content_length >= BUFFER_SIZE) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Invalid employee data");
                close(client_fd);
                continue;
            }

            while (body_received < content_length) {
                ssize_t n = read(client_fd,
                    buffer + header_length + body_received,
                    content_length - body_received);

                if (n <= 0)
                    break;

                body_received += (int)n;
            }

            if (body_received != content_length) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Incomplete employee data");
                close(client_fd);
                continue;
            }

            buffer[header_length + content_length] = '\0';
            char *body = buffer + header_length;

            char id[100] = "";
            char name[150] = "";
            char email[150] = "";
            char department[100] = "";
            char salary_text[50] = "";

            int valid =
                get_field(body, "employee_id", id, sizeof(id)) &&
                get_field(body, "name", name, sizeof(name)) &&
                get_field(body, "email", email, sizeof(email)) &&
                get_field(body, "department", department, sizeof(department)) &&
                get_field(body, "salary", salary_text, sizeof(salary_text));

            char *endptr;
            errno = 0;
            double salary = strtod(salary_text, &endptr);

            if (!valid ||
                !valid_field(id) ||
                !valid_field(name) ||
                !valid_field(email) ||
                !valid_field(department) ||
                !valid_field(salary_text) ||
                errno == ERANGE ||
                endptr == salary_text ||
                *endptr != '\0' ||
                salary <= 0) {

                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Invalid employee details");
            }
            else if (update_employee(id, name, email,
                                     department, salary)) {
                send_response(client_fd, "200 OK",
                              "text/plain", "Employee updated successfully");
            }
            else {
                send_response(client_fd, "404 Not Found",
                              "text/plain", "Employee not found");
            }
        }

        /* DELETE EMPLOYEE */

        else if (strcmp(method, "POST") == 0 &&
                 strcmp(path, "/api/employees/delete") == 0) {

            char *length_header = strstr(buffer, "Content-Length:");

            if (!length_header) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Missing content length");
                close(client_fd);
                continue;
            }

            int content_length = atoi(length_header + 15);
            int header_length = (int)(header_end + 4 - buffer);
            int body_received = (int)received - header_length;

            if (content_length <= 0 ||
                content_length > 6000 ||
                body_received < 0 ||
                header_length + content_length >= BUFFER_SIZE) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Invalid delete request");
                close(client_fd);
                continue;
            }

            while (body_received < content_length) {
                ssize_t n = read(client_fd,
                    buffer + header_length + body_received,
                    content_length - body_received);

                if (n <= 0)
                    break;

                body_received += (int)n;
            }

            if (body_received != content_length) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Incomplete delete request");
                close(client_fd);
                continue;
            }

            buffer[header_length + content_length] = '\0';
            char *body = buffer + header_length;

            char id[100] = "";

            if (!get_field(body, "employee_id", id, sizeof(id)) ||
                !valid_field(id)) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Invalid employee ID");
            }
            else if (delete_employee(id)) {
                send_response(client_fd, "200 OK",
                              "text/plain", "Employee deleted successfully");
            }
            else {
                send_response(client_fd, "404 Not Found",
                              "text/plain", "Employee not found");
            }
        }
	/* GET EMPLOYEE RECORDS */

        else if (strcmp(method, "GET") == 0 &&
                 strcmp(path, "/api/employees") == 0) {

            FILE *file = fopen("data/employees.txt", "r");

            if (!file) {
                send_response(client_fd, "500 Internal Server Error",
                              "text/plain", "Unable to read employees");
            }
            else {
                char records[6000] = "";
                char line[512];

                while (fgets(line, sizeof(line), file)) {
                    strncat(records, line,
                            sizeof(records) - strlen(records) - 1);
                }

                fclose(file);

                send_response(client_fd, "200 OK",
                              "text/plain", records);
            }
        }

        /* GET ATTENDANCE RECORDS */

        else if (strcmp(method, "GET") == 0 &&
                 strcmp(path, "/api/attendance") == 0) {

            FILE *file = fopen("data/attendance.txt", "r");

            if (!file) {
                send_response(client_fd, "200 OK",
                              "text/plain", "");
            }
            else {
                char records[6000] = "";
                char line[512];

                while (fgets(line, sizeof(line), file)) {
                    strncat(records, line,
                            sizeof(records) - strlen(records) - 1);
                }

                fclose(file);

                send_response(client_fd, "200 OK",
                              "text/plain", records);
            }
        }

        /* STATIC WEB PAGES */

        else if (strcmp(method, "GET") == 0) {

            if (strcmp(path, "/") == 0)
                strcpy(path, "/index.html");

            char *query = strchr(path, '?');

            if (query)
                *query = '\0';

            if (strstr(path, "..") || strchr(path, '\\')) {
                send_response(client_fd, "400 Bad Request",
                              "text/plain", "Invalid path");
            }
            else {
                char filename[1024];

                snprintf(filename, sizeof(filename),
                         "web%s", path);

                FILE *file = fopen(filename, "rb");

                if (!file) {
                    send_response(client_fd, "404 Not Found",
                                  "text/plain", "Not Found");
                }
                else {
                    fseek(file, 0, SEEK_END);
                    long file_size = ftell(file);
                    rewind(file);

                    const char *type = "text/html";

                    if (strstr(filename, ".css"))
                        type = "text/css";
                    else if (strstr(filename, ".js"))
                        type = "application/javascript";

                    char header[512];

                    int header_size = snprintf(header, sizeof(header),
                        "HTTP/1.1 200 OK\r\n"
                        "Content-Type: %s\r\n"
                        "Content-Length: %ld\r\n"
                        "Connection: close\r\n\r\n",
                        type, file_size);

                    write(client_fd, header, header_size);

                    char file_buffer[4096];
                    size_t count;

                    while ((count = fread(file_buffer, 1,
                           sizeof(file_buffer), file)) > 0) {
                        write(client_fd, file_buffer, count);
                    }

                    fclose(file);
                }
            }
        }

        else {
            send_response(client_fd, "405 Method Not Allowed",
                          "text/plain", "Method not allowed");
        }

        close(client_fd);
    }

    close(server_fd);
}
